/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_sus_map.c - CMD_SUSFS_ADD_SUS_MAP (6/6 /proc/self/ channels)
 * Hides marked file-backed VMAs from:
 *   1. /proc/self/maps          (show_map_vma)
 *   2. /proc/self/smaps         (show_smap)
 *   3. /proc/self/smaps_rollup  (smaps_pte_range)
 *   4. /proc/self/map_files     (proc_map_files_lookup + proc_map_files_readdir)
 *   5. /proc/self/pagemap       (pagemap_read)
 *   6. /proc/self/mem           (mem_rw)
 */
#include "susfs_core.h"

#define MAX_SUS_MAPS       64
#define MAX_ACTIVE_READDIR 8
#define SUS_PAGE_SIZE      4096ULL
#define SUS_PM_ENTRY_BYTES 8ULL

struct sus_map_entry {
    int used;
    uint32_t dev;
    uint64_t ino;
    char path[SUSFS_MAX_LEN_PATHNAME];
};

typedef int (*down_read_trylock_fn_t)(void *sem);
typedef void (*up_read_fn_t)(void *sem);
typedef void *(*find_vma_fn_t)(void *mm, unsigned long addr);
typedef void *(*get_task_mm_fn_t)(void *task);
typedef void (*mmput_fn_t)(void *mm);

static down_read_trylock_fn_t g_down_read_trylock = NULL;
static up_read_fn_t g_up_read = NULL;
static find_vma_fn_t g_find_vma = NULL;
static get_task_mm_fn_t g_get_task_mm = NULL;
static mmput_fn_t g_mmput = NULL;

static sus_lock_t g_map_lock = { 0 };
static struct sus_map_entry g_maps[MAX_SUS_MAPS];
static int g_map_count = 0;

/* Lockless per-task tracker for active proc_map_files_readdir calls */
static void *g_readdir_tasks[MAX_ACTIVE_READDIR] = { NULL };

#define NUM_MAP_HOOKS 8
static void *g_map_addrs[NUM_MAP_HOOKS] = { NULL };
static int g_map_hooked[NUM_MAP_HOOKS] = { 0 };
static const char *g_map_syms[NUM_MAP_HOOKS] = {
    "show_map_vma",               /* 0 */
    "show_smap",                  /* 1 */
    "smaps_pte_range",            /* 2 */
    "proc_map_files_lookup",      /* 3 */
    "proc_map_files_readdir",     /* 4 */
    "pagemap_read",               /* 5 */
    "mem_rw",                     /* 6 */
    "proc_map_files_instantiate", /* 7: prevents dcache population during readdir */
};

static inline void *get_current_task(void)
{
    void *tsk;
    __asm__ volatile("mrs %0, sp_el0" : "=r"(tsk));
    return tsk;
}

static int is_dev_ino_sus_map(uint32_t dev, uint64_t ino)
{
    int i, found = 0;

    if (ino == 0)
        return 0;
    sus_lock(&g_map_lock);
    for (i = 0; i < MAX_SUS_MAPS; i++) {
        if (g_maps[i].used && g_maps[i].ino == ino &&
            (g_maps[i].dev == 0 || dev == 0 || g_maps[i].dev == dev)) {
            found = 1;
            break;
        }
    }
    sus_unlock(&g_map_lock);
    return found;
}

static int vma_is_sus_map(const void *vma)
{
    void *vm_file, *inode, *sb, *as;
    uint32_t dev;
    uint64_t ino;

    if (__atomic_load_n(&g_map_count, __ATOMIC_ACQUIRE) <= 0)
        return 0;
    if (!sus_kptr_valid(vma) || !sus_is_target_app())
        return 0;

    vm_file = rd_ptr(vma, OFF_VMA_VM_FILE);
    if (!sus_kptr_valid(vm_file))
        return 0;

    inode = rd_ptr(vm_file, OFF_FILE_F_INODE);
    if (!sus_kptr_valid(inode))
        return 0;

    as = rd_ptr(inode, OFF_INODE_I_MAPPING);
    ino = rd_u64(inode, OFF_INODE_I_INO);
    sb  = rd_ptr(inode, OFF_INODE_I_SB);
    dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;

    if (sus_test_as_bit(as, AS_FLAGS_SUS_MAP))
        return is_dev_ino_sus_map(dev, ino);

    return is_dev_ino_sus_map(dev, ino);
}

static int parse_hex_vma_range(const char *s, int len, unsigned long *out_start, unsigned long *out_end)
{
    unsigned long v1 = 0, v2 = 0;
    int i = 0, got1 = 0, got2 = 0;

    if (!s || len < 3)
        return 0;
    while (i < len && s[i] != '-') {
        char c = s[i++];
        if (c >= '0' && c <= '9')      { v1 = (v1 << 4) | (unsigned long)(c - '0'); got1 = 1; }
        else if (c >= 'a' && c <= 'f') { v1 = (v1 << 4) | (unsigned long)(c - 'a' + 10); got1 = 1; }
        else if (c >= 'A' && c <= 'F') { v1 = (v1 << 4) | (unsigned long)(c - 'A' + 10); got1 = 1; }
        else return 0;
    }
    if (!got1 || i >= len || s[i] != '-')
        return 0;
    i++;
    while (i < len) {
        char c = s[i++];
        if (c >= '0' && c <= '9')      { v2 = (v2 << 4) | (unsigned long)(c - '0'); got2 = 1; }
        else if (c >= 'a' && c <= 'f') { v2 = (v2 << 4) | (unsigned long)(c - 'a' + 10); got2 = 1; }
        else if (c >= 'A' && c <= 'F') { v2 = (v2 << 4) | (unsigned long)(c - 'A' + 10); got2 = 1; }
        else return 0;
    }
    if (!got2 || v2 <= v1)
        return 0;
    *out_start = v1;
    *out_end = v2;
    return 1;
}

static int range_hits_sus_map_vma(void *mm, unsigned long start, unsigned long end)
{
    void *sem, *vma;
    int hit = 0;

    if (!sus_kptr_valid(mm) || !g_down_read_trylock || !g_up_read || !g_find_vma)
        return 0;

    sem = (uint8_t *)mm + OFF_MM_MMAP_SEM;
    if (!g_down_read_trylock(sem))
        return 0;

    vma = g_find_vma(mm, start);
    while (sus_kptr_valid(vma)) {
        unsigned long vs = (unsigned long)rd_u64(vma, OFF_VMA_VM_START);
        if (vs >= end)
            break;
        if (vma_is_sus_map(vma)) {
            hit = 1;
            break;
        }
        vma = rd_ptr(vma, OFF_VMA_VM_NEXT);
    }

    g_up_read(sem);
    return hit;
}

/* 1. /proc/self/maps */
static void before_show_map_vma(hook_fargs3_t *args, void *udata)
{
    if (vma_is_sus_map((const void *)args->arg1)) {
        args->skip_origin = 1;
        args->ret = 0;
    }
}

/* 2. /proc/self/smaps */
static void before_show_smap(hook_fargs2_t *args, void *udata)
{
    if (vma_is_sus_map((const void *)args->arg1)) {
        args->skip_origin = 1;
        args->ret = 0;
    }
}

/* 3. /proc/self/smaps_rollup (and smaps PTE gather) */
static void before_smaps_pte_range(hook_fargs4_t *args, void *udata)
{
    const void *walk = (const void *)args->arg3;
    const void *vma;

    if (__atomic_load_n(&g_map_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!sus_kptr_valid(walk))
        return;
    vma = rd_ptr(walk, OFF_MM_WALK_VMA);
    if (vma_is_sus_map(vma)) {
        args->skip_origin = 1;
        args->ret = 0;
    }
}

static int dentry_hits_sus_map(void *dentry)
{
    const char *dname;
    uint32_t dlen;
    unsigned long vs = 0, ve = 0;
    void *tsk, *mm;
    int hit;

    if (__atomic_load_n(&g_map_count, __ATOMIC_ACQUIRE) <= 0)
        return 0;
    if (!sus_kptr_valid(dentry) || !sus_is_target_app() || !g_get_task_mm || !g_mmput)
        return 0;

    dname = (const char *)rd_ptr(dentry, OFF_DENTRY_D_NAME_NAME);
    dlen  = rd_u32(dentry, OFF_DENTRY_D_NAME_LEN);
    if (!sus_kptr_valid(dname) || dlen == 0 || dlen > 40)
        return 0;
    if (!parse_hex_vma_range(dname, (int)dlen, &vs, &ve))
        return 0;

    tsk = get_current_task();
    mm = sus_kptr_valid(tsk) ? g_get_task_mm(tsk) : NULL;
    if (!sus_kptr_valid(mm))
        return 0;

    hit = range_hits_sus_map_vma(mm, vs, ve);
    g_mmput(mm);
    return hit;
}

/* 4a. /proc/self/map_files lookup */
static void before_proc_map_files_lookup(hook_fargs3_t *args, void *udata)
{
    if (dentry_hits_sus_map((void *)args->arg1)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ENOENT;
    }
}

/* 4c. /proc/self/map_files instantiate (prevents readdir from caching hidden dentries) */
static void before_proc_map_files_instantiate(hook_fargs3_t *args, void *udata)
{
    if (dentry_hits_sus_map((void *)args->arg0)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ENOENT;
    }
}

/* 4b. /proc/self/map_files readdir tracker */
static void before_proc_map_files_readdir(hook_fargs2_t *args, void *udata)
{
    void *tsk = get_current_task();
    int i;

    args->local.data0 = (uint64_t)-1;
    if (__atomic_load_n(&g_map_count, __ATOMIC_ACQUIRE) <= 0 || !sus_is_target_app())
        return;

    for (i = 0; i < MAX_ACTIVE_READDIR; i++) {
        void *expected = NULL;
        if (__atomic_compare_exchange_n(&g_readdir_tasks[i], &expected, tsk, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
            args->local.data0 = (uint64_t)i;
            break;
        }
    }
}

static void after_proc_map_files_readdir(hook_fargs2_t *args, void *udata)
{
    int slot = (int)args->local.data0;
    if (slot >= 0 && slot < MAX_ACTIVE_READDIR)
        __atomic_store_n(&g_readdir_tasks[slot], NULL, __ATOMIC_RELEASE);
}

int feat_sus_map_should_hide_map_files_entry(const char *name, int namlen)
{
    void *tsk;
    unsigned long vs = 0, ve = 0;
    void *mm;
    int i, active = 0, hit = 0;

    if (__atomic_load_n(&g_map_count, __ATOMIC_ACQUIRE) <= 0)
        return 0;

    tsk = get_current_task();
    for (i = 0; i < MAX_ACTIVE_READDIR; i++) {
        if (__atomic_load_n(&g_readdir_tasks[i], __ATOMIC_ACQUIRE) == tsk) {
            active = 1;
            break;
        }
    }
    if (!active || !parse_hex_vma_range(name, namlen, &vs, &ve))
        return 0;
    if (!g_get_task_mm || !g_mmput)
        return 0;

    mm = g_get_task_mm(tsk);
    if (!sus_kptr_valid(mm))
        return 0;

    hit = range_hits_sus_map_vma(mm, vs, ve);
    g_mmput(mm);
    return hit;
}

/* 5. /proc/self/pagemap */
static void before_pagemap_read(hook_fargs4_t *args, void *udata)
{
    void *file = (void *)args->arg0;
    void *ppos = (void *)args->arg3;

    args->local.data0 = 0;
    args->local.data1 = 0;
    args->local.data2 = 0;

    if (__atomic_load_n(&g_map_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!sus_kptr_valid(file) || !sus_kptr_valid(ppos) || !sus_is_target_app())
        return;

    args->local.data0 = (uint64_t)rd_ptr(file, OFF_FILE_PRIVATE_DATA); /* mm */
    args->local.data1 = args->arg1;                                    /* user buf */
    args->local.data2 = rd_u64(ppos, 0);                               /* initial *ppos */
}

static void after_pagemap_read(hook_fargs4_t *args, void *udata)
{
    void *mm = (void *)args->local.data0;
    uint8_t __user *ubuf = (uint8_t __user *)args->local.data1;
    uint64_t start_pos = args->local.data2;
    long nread = (long)args->ret;
    uint64_t start_vaddr, end_vaddr;
    void *sem, *vma;
    struct {
        uint64_t off;
        uint64_t len;
    } ranges[16];
    int nr = 0, i;
    uint8_t zeros[256];

    if (!sus_kptr_valid(mm) || !ubuf || nread <= 0)
        return;
    if (!g_down_read_trylock || !g_up_read || !g_find_vma)
        return;

    start_vaddr = (start_pos / SUS_PM_ENTRY_BYTES) * SUS_PAGE_SIZE;
    end_vaddr   = ((start_pos + (uint64_t)nread) / SUS_PM_ENTRY_BYTES) * SUS_PAGE_SIZE;
    if (end_vaddr <= start_vaddr)
        return;

    /* Collect overlapping byte slices under mmap_sem, then unlock BEFORE copy_to_user */
    sem = (uint8_t *)mm + OFF_MM_MMAP_SEM;
    if (!g_down_read_trylock(sem))
        return;

    vma = g_find_vma(mm, start_vaddr);
    while (sus_kptr_valid(vma) && nr < 16) {
        uint64_t vs = rd_u64(vma, OFF_VMA_VM_START);
        uint64_t ve = rd_u64(vma, OFF_VMA_VM_END);
        if (vs >= end_vaddr)
            break;
        if (vma_is_sus_map(vma)) {
            uint64_t ov_s = vs > start_vaddr ? vs : start_vaddr;
            uint64_t ov_e = ve < end_vaddr ? ve : end_vaddr;
            if (ov_e > ov_s) {
                uint64_t byte_off = ((ov_s - start_vaddr) / SUS_PAGE_SIZE) * SUS_PM_ENTRY_BYTES;
                uint64_t byte_len = ((ov_e - ov_s) / SUS_PAGE_SIZE) * SUS_PM_ENTRY_BYTES;
                if (byte_off + byte_len <= (uint64_t)nread) {
                    ranges[nr].off = byte_off;
                    ranges[nr].len = byte_len;
                    nr++;
                }
            }
        }
        vma = rd_ptr(vma, OFF_VMA_VM_NEXT);
    }

    g_up_read(sem);

    if (nr <= 0)
        return;

    memset(zeros, 0, sizeof(zeros));
    for (i = 0; i < nr; i++) {
        uint64_t done = 0;
        while (done < ranges[i].len) {
            uint64_t chunk = ranges[i].len - done;
            if (chunk > sizeof(zeros))
                chunk = sizeof(zeros);
            compat_copy_to_user(ubuf + ranges[i].off + done, zeros, (int)chunk);
            done += chunk;
        }
    }
}

/* 6. /proc/self/mem */
static void before_mem_rw(hook_fargs5_t *args, void *udata)
{
    void *file = (void *)args->arg0;
    unsigned long count = (unsigned long)args->arg2;
    void *ppos = (void *)args->arg3;
    void *mm;
    unsigned long start, end;

    if (__atomic_load_n(&g_map_count, __ATOMIC_ACQUIRE) <= 0 || count == 0)
        return;
    if (!sus_kptr_valid(file) || !sus_kptr_valid(ppos) || !sus_is_target_app())
        return;

    mm = rd_ptr(file, OFF_FILE_PRIVATE_DATA);
    start = (unsigned long)rd_u64(ppos, 0);
    end = start + count;
    if (end < start)
        end = ~0UL;

    if (range_hits_sus_map_vma(mm, start, end)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_EIO;
    }
}

int feat_add_sus_map(const char *pathname)
{
    uint32_t dev = 0;
    uint64_t ino = 0;
    void *as = NULL;
    int i, slot = -1;

    if (!pathname || pathname[0] != '/')
        return -SUS_EINVAL;

    if (sus_resolve_path_dev_ino(pathname, &dev, &ino, &as) == 0 && as)
        sus_set_as_bit(as, AS_FLAGS_SUS_MAP);

    sus_lock(&g_map_lock);
    for (i = 0; i < MAX_SUS_MAPS; i++) {
        if (g_maps[i].used && strcmp(g_maps[i].path, pathname) == 0) {
            g_maps[i].dev = dev;
            g_maps[i].ino = ino;
            sus_unlock(&g_map_lock);
            SUS_LOGI("add_sus_map updated '%s' ino=%llu\n", pathname, (unsigned long long)ino);
            return 0;
        }
        if (!g_maps[i].used && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        sus_unlock(&g_map_lock);
        return -SUS_ENOSPC;
    }
    g_maps[slot].used = 1;
    g_maps[slot].dev = dev;
    g_maps[slot].ino = ino;
    sus_str_copy(g_maps[slot].path, pathname, sizeof(g_maps[slot].path));
    __atomic_fetch_add(&g_map_count, 1, __ATOMIC_RELEASE);
    sus_unlock(&g_map_lock);

    SUS_LOGI("add_sus_map added '%s' dev=0x%x ino=%llu\n",
             pathname, dev, (unsigned long long)ino);
    return 0;
}

void feat_sus_map_clear(void)
{
    int i;

    sus_lock(&g_map_lock);
    for (i = 0; i < MAX_SUS_MAPS; i++)
        g_maps[i].used = 0;
    __atomic_store_n(&g_map_count, 0, __ATOMIC_RELEASE);
    sus_unlock(&g_map_lock);
}

int feat_sus_map_count(void)
{
    return __atomic_load_n(&g_map_count, __ATOMIC_RELAXED);
}

int feat_sus_map_init(void)
{
    int i, ok = 0;

    g_down_read_trylock = (down_read_trylock_fn_t)kallsyms_lookup_name("down_read_trylock");
    g_up_read           = (up_read_fn_t)kallsyms_lookup_name("up_read");
    g_find_vma          = (find_vma_fn_t)kallsyms_lookup_name("find_vma");
    g_get_task_mm       = (get_task_mm_fn_t)kallsyms_lookup_name("get_task_mm");
    g_mmput             = (mmput_fn_t)kallsyms_lookup_name("mmput");

    for (i = 0; i < NUM_MAP_HOOKS; i++) {
        hook_err_t err = HOOK_NO_ERR;
        g_map_addrs[i] = (void *)kallsyms_lookup_name(g_map_syms[i]);
        if (!g_map_addrs[i])
            continue;
        switch (i) {
        case 0: err = hook_wrap3(g_map_addrs[i], before_show_map_vma, NULL, NULL); break;
        case 1: err = hook_wrap2(g_map_addrs[i], before_show_smap, NULL, NULL); break;
        case 2: err = hook_wrap4(g_map_addrs[i], before_smaps_pte_range, NULL, NULL); break;
        case 3: err = hook_wrap3(g_map_addrs[i], before_proc_map_files_lookup, NULL, NULL); break;
        case 4: err = hook_wrap2(g_map_addrs[i], before_proc_map_files_readdir, after_proc_map_files_readdir, NULL); break;
        case 5: err = hook_wrap4(g_map_addrs[i], before_pagemap_read, after_pagemap_read, NULL); break;
        case 6: err = hook_wrap5(g_map_addrs[i], before_mem_rw, NULL, NULL); break;
        case 7: err = hook_wrap3(g_map_addrs[i], before_proc_map_files_instantiate, NULL, NULL); break;
        }
        if (err == HOOK_NO_ERR) {
            g_map_hooked[i] = 1;
            ok++;
        }
    }
    return ok >= 2 ? 0 : -1;
}

void feat_sus_map_exit(void)
{
    int i;

    feat_sus_map_clear();
    for (i = NUM_MAP_HOOKS - 1; i >= 0; i--) {
        if (g_map_hooked[i] && g_map_addrs[i]) {
            unhook(g_map_addrs[i]);
            g_map_hooked[i] = 0;
        }
    }
}
