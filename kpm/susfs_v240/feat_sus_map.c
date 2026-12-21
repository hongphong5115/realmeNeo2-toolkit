/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_sus_map.c - CMD_SUSFS_ADD_SUS_MAP
 * Hides marked file-backed VMAs from /proc/self/maps, smaps, and smaps_rollup.
 */
#include "susfs_core.h"

#define MAX_SUS_MAPS 64

struct sus_map_entry {
    int used;
    uint32_t dev;
    uint64_t ino;
    char path[SUSFS_MAX_LEN_PATHNAME];
};

static sus_lock_t g_map_lock = { 0 };
static struct sus_map_entry g_maps[MAX_SUS_MAPS];
static int g_map_count = 0;

static void *g_show_map_vma_addr = NULL;
static int g_show_map_vma_hooked = 0;
static void *g_show_smap_addr = NULL;
static int g_show_smap_hooked = 0;

static int vma_is_sus_map(const void *vma)
{
    void *vm_file, *inode, *sb, *as;
    uint32_t dev;
    uint64_t ino;
    int i, found = 0;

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
    if (sus_test_as_bit(as, AS_FLAGS_SUS_MAP))
        return 1;

    ino = rd_u64(inode, OFF_INODE_I_INO);
    sb  = rd_ptr(inode, OFF_INODE_I_SB);
    dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;

    sus_lock(&g_map_lock);
    for (i = 0; i < MAX_SUS_MAPS; i++) {
        if (g_maps[i].used && g_maps[i].ino == ino && g_maps[i].dev == dev && ino != 0) {
            found = 1;
            break;
        }
    }
    sus_unlock(&g_map_lock);
    return found;
}

static void before_show_map_vma(hook_fargs3_t *args, void *udata)
{
    if (vma_is_sus_map((const void *)args->arg1)) {
        args->skip_origin = 1;
        args->ret = 0;
    }
}

static void before_show_smap(hook_fargs2_t *args, void *udata)
{
    if (vma_is_sus_map((const void *)args->arg1)) {
        args->skip_origin = 1;
        args->ret = 0;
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
    g_show_map_vma_addr = (void *)kallsyms_lookup_name("show_map_vma");
    if (g_show_map_vma_addr &&
        hook_wrap3(g_show_map_vma_addr, before_show_map_vma, NULL, NULL) == HOOK_NO_ERR)
        g_show_map_vma_hooked = 1;

    g_show_smap_addr = (void *)kallsyms_lookup_name("show_smap");
    if (g_show_smap_addr &&
        hook_wrap2(g_show_smap_addr, before_show_smap, NULL, NULL) == HOOK_NO_ERR)
        g_show_smap_hooked = 1;

    return (g_show_map_vma_hooked && g_show_smap_hooked) ? 0 : -1;
}

void feat_sus_map_exit(void)
{
    __atomic_store_n(&g_map_count, 0, __ATOMIC_SEQ_CST);
    if (g_show_smap_hooked && g_show_smap_addr) {
        unhook(g_show_smap_addr);
        g_show_smap_hooked = 0;
    }
    if (g_show_map_vma_hooked && g_show_map_vma_addr) {
        unhook(g_show_map_vma_addr);
        g_show_map_vma_hooked = 0;
    }
}
