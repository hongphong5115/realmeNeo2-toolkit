/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_sus_path.c - CMD_SUSFS_ADD_SUS_PATH, CMD_SUSFS_ADD_SUS_PATH_LOOP,
 *                   CMD_SUSFS_SET_SUS_PATH_UID_FILTER (allowlist),
 *                   CMD_SUSFS_ADD_OPEN_REDIRECT
 * Deep VFS hooks: do_sys_open, vfs_statx, faccessat, readlinkat, filldir*,
 *                 inode_permission, inotify_add_watch, inotify_show_fdinfo.
 */
#include "susfs_core.h"

#define MAX_SUS_PATHS       128
#define MAX_SUS_LOOP_PATHS  64
#define MAX_LOOP_DYN_INOS   64
#define MAX_OPEN_REDIRECTS  32
#define MAX_REDIR_TASKS     8

typedef void *(*filp_open_fn_t)(const char *filename, int flags, uint16_t mode);
typedef int (*filp_close_fn_t)(void *filp, void *id);

struct sus_path_entry {
    int used;
    uint32_t dev;
    uint64_t ino;
    char path[SUSFS_MAX_LEN_PATHNAME];
    char base[96];
    size_t path_len;
};

struct sus_dyn_ino {
    int used;
    uint32_t dev;
    uint64_t ino;
    char base[96];
};

struct open_redir_entry {
    int used;
    int uid_scheme;
    uint32_t dev;
    uint64_t ino;
    char target[SUSFS_MAX_LEN_PATHNAME];
    char redirected[SUSFS_MAX_LEN_PATHNAME];
};

static filp_open_fn_t g_filp_open = NULL;
static filp_close_fn_t g_filp_close = NULL;

static sus_lock_t g_path_lock = { 0 };
static struct sus_path_entry g_paths[MAX_SUS_PATHS];
static int g_path_count = 0;

static struct sus_path_entry g_loop_paths[MAX_SUS_LOOP_PATHS];
static int g_loop_count = 0;
static struct sus_dyn_ino g_loop_dyn[MAX_LOOP_DYN_INOS];
static int g_loop_dyn_count = 0;
static unsigned int g_loop_dyn_next = 0;

static uint64_t g_path_uid_bitmap[SUSFS_UID_BITMAP_WORDS];
static int g_path_uid_filter_count = 0;

static struct open_redir_entry g_redirs[MAX_OPEN_REDIRECTS];
static int g_redir_count = 0;
static void *g_redir_tasks[MAX_REDIR_TASKS] = { NULL };

#define NUM_PATH_HOOKS 15
static void *g_hooks[NUM_PATH_HOOKS] = { NULL };
static int g_hooked[NUM_PATH_HOOKS] = { 0 };
static const char *g_syms[NUM_PATH_HOOKS] = {
    "do_sys_open",                   /* 0 */
    "vfs_statx",                     /* 1 */
    "__arm64_sys_faccessat",         /* 2 */
    "__arm64_sys_readlinkat",        /* 3 */
    "filldir64",                     /* 4 */
    "filldir",                       /* 5 */
    "compat_filldir",                /* 6 */
    "compat_fillonedir",             /* 7 */
    "inode_permission",              /* 8 */
    "__arm64_sys_inotify_add_watch", /* 9 */
    "inotify_show_fdinfo",           /* 10 */
    "inode_permission2",             /* 11 (OPLUS/Android 4.19 VFS entry) */
    "do_filp_open",                  /* 12 (inode-level open_redirect: rel + symlink) */
    "d_instantiate",                 /* 13 (realtime sus_path_loop new-file stamping) */
    "d_instantiate_new",             /* 14 (F2FS/ext4 brand-new file creation path) */
};

static inline void *path_current_task(void)
{
    void *tsk;
    __asm__ volatile("mrs %0, sp_el0" : "=r"(tsk));
    return tsk;
}

static void extract_basename(const char *path, char *out, size_t max_len)
{
    const char *slash = path;
    const char *p = path;

    while (*p) {
        if (*p == '/' && p[1] != '\0')
            slash = p + 1;
        p++;
    }
    sus_str_copy(out, slash, max_len);
}

static int path_matches_entry(const char *kpath, const struct sus_path_entry *e)
{
    size_t elen = e->path_len;

    if (!e->used || elen == 0)
        return 0;
    if (!sus_str_starts_with(kpath, e->path))
        return 0;
    return (kpath[elen] == '\0' || kpath[elen] == '/');
}

/*
 * Simonpunk v2.4.0 semantics:
 * sus_path_uid_filter is an ALLOWLIST of apps allowed to SEE sus_paths.
 * When filter_count > 0:
 *   - UID in bitmap  -> allowed to see (return 0, do NOT hide)
 *   - UID not in map -> hidden (return 1, DO hide)
 */
static int should_apply_sus_path_to_current(void)
{
    int fcnt;

    if (!sus_is_target_app())
        return 0;
    fcnt = __atomic_load_n(&g_path_uid_filter_count, __ATOMIC_ACQUIRE);
    if (fcnt > 0)
        return !sus_uid_in_bitmap(g_path_uid_bitmap, (uint32_t)current_uid());
    return 1;
}

static int is_path_hidden_str(const char *kpath)
{
    int i, hit = 0;

    if (!kpath || kpath[0] != '/')
        return 0;

    sus_lock(&g_path_lock);
    if (g_path_count > 0) {
        for (i = 0; i < MAX_SUS_PATHS; i++) {
            if (path_matches_entry(kpath, &g_paths[i])) {
                hit = 1;
                break;
            }
        }
    }
    if (!hit && g_loop_count > 0) {
        for (i = 0; i < MAX_SUS_LOOP_PATHS; i++) {
            if (path_matches_entry(kpath, &g_loop_paths[i])) {
                hit = 1;
                break;
            }
        }
    }
    sus_unlock(&g_path_lock);
    return hit;
}

static int is_dev_ino_hidden(uint32_t dev, uint64_t ino)
{
    int i, hit = 0;

    if (ino == 0)
        return 0;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_SUS_PATHS; i++) {
        if (g_paths[i].used && g_paths[i].ino == ino &&
            (g_paths[i].dev == 0 || dev == 0 || g_paths[i].dev == dev)) {
            hit = 1;
            break;
        }
    }
    if (!hit) {
        for (i = 0; i < MAX_SUS_LOOP_PATHS; i++) {
            if (g_loop_paths[i].used && g_loop_paths[i].ino == ino &&
                (g_loop_paths[i].dev == 0 || dev == 0 || g_loop_paths[i].dev == dev)) {
                hit = 1;
                break;
            }
        }
    }
    if (!hit && g_loop_dyn_count > 0) {
        for (i = 0; i < MAX_LOOP_DYN_INOS; i++) {
            if (g_loop_dyn[i].used && g_loop_dyn[i].ino == ino &&
                (g_loop_dyn[i].dev == 0 || dev == 0 || g_loop_dyn[i].dev == dev)) {
                hit = 1;
                break;
            }
        }
    }
    sus_unlock(&g_path_lock);
    return hit;
}

static int redir_scheme_matches(int scheme)
{
    uid_t raw = current_uid();
    unsigned int app_id = (unsigned int)(raw % 100000U);

    switch (scheme) {
    case UID_NON_APP_PROC:
        return app_id < SUSFS_UID_FILTER_MIN_UID;
    case UID_ROOT_PROC_EXCEPT_SU_PROC:
        return raw == 0;
    case UID_NON_SU_PROC:
        return raw != 0 && is_su_allow_uid(raw) == 0;
    case UID_UMOUNTED_APP_PROC:
    case UID_UMOUNTED_PROC:
    default:
        return sus_is_target_app();
    }
}

static int lookup_open_redirect(const char *kpath, char *out_redir, size_t max_len)
{
    int i, hit = 0;

    if (__atomic_load_n(&g_redir_count, __ATOMIC_ACQUIRE) <= 0)
        return 0;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_OPEN_REDIRECTS; i++) {
        if (g_redirs[i].used && strcmp(kpath, g_redirs[i].target) == 0) {
            if (redir_scheme_matches(g_redirs[i].uid_scheme)) {
                sus_str_copy(out_redir, g_redirs[i].redirected, max_len);
                hit = 1;
            }
            break;
        }
    }
    sus_unlock(&g_path_lock);
    return hit;
}

static int lookup_open_redirect_by_ino(uint32_t dev, uint64_t ino, char *out_redir, size_t max_len)
{
    int i, hit = 0;

    if (ino == 0 || __atomic_load_n(&g_redir_count, __ATOMIC_ACQUIRE) <= 0)
        return 0;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_OPEN_REDIRECTS; i++) {
        if (g_redirs[i].used && g_redirs[i].ino == ino &&
            (g_redirs[i].dev == 0 || dev == 0 || g_redirs[i].dev == dev)) {
            if (redir_scheme_matches(g_redirs[i].uid_scheme)) {
                sus_str_copy(out_redir, g_redirs[i].redirected, max_len);
                hit = 1;
            }
            break;
        }
    }
    sus_unlock(&g_path_lock);
    return hit;
}

static int redir_task_is_active(void *tsk)
{
    int i;
    for (i = 0; i < MAX_REDIR_TASKS; i++) {
        if (__atomic_load_n(&g_redir_tasks[i], __ATOMIC_ACQUIRE) == tsk)
            return 1;
    }
    return 0;
}

static int redir_task_enter(void *tsk)
{
    int i;
    for (i = 0; i < MAX_REDIR_TASKS; i++) {
        void *expected = NULL;
        if (__atomic_compare_exchange_n(&g_redir_tasks[i], &expected, tsk, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_RELAXED))
            return i;
    }
    return -1;
}

static void redir_task_leave(int slot)
{
    if (slot >= 0 && slot < MAX_REDIR_TASKS)
        __atomic_store_n(&g_redir_tasks[slot], NULL, __ATOMIC_RELEASE);
}

static void before_do_filp_open(hook_fargs3_t *args, void *udata)
{
    void *tsk;

    args->local.data0 = 0;
    if (__atomic_load_n(&g_redir_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!g_filp_open || !g_filp_close)
        return;
    tsk = path_current_task();
    if (redir_task_is_active(tsk))
        return;
    args->local.data0 = args->arg2; /* const struct open_flags *op */
}

static void after_do_filp_open(hook_fargs3_t *args, void *udata)
{
    const void *op = (const void *)args->local.data0;
    void *filp = (void *)args->ret;
    void *inode, *as, *sb, *new_filp, *tsk;
    uint32_t dev;
    uint64_t ino;
    char redir[SUSFS_MAX_LEN_PATHNAME];
    int slot, open_flag;
    uint16_t mode;

    if (!op || !sus_kptr_valid(op) || !sus_kptr_valid(filp))
        return;

    inode = rd_ptr(filp, OFF_FILE_F_INODE);
    if (!sus_kptr_valid(inode))
        return;
    as = rd_ptr(inode, OFF_INODE_I_MAPPING);
    if (!sus_test_as_bit(as, AS_FLAGS_OPEN_REDIRECT))
        return;

    ino = rd_u64(inode, OFF_INODE_I_INO);
    sb  = rd_ptr(inode, OFF_INODE_I_SB);
    dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;

    if (!lookup_open_redirect_by_ino(dev, ino, redir, sizeof(redir)))
        return;

    tsk = path_current_task();
    slot = redir_task_enter(tsk);
    if (slot < 0)
        return;

    open_flag = (int)rd_u32(op, OFF_OPEN_FLAGS_OPEN_FLAG);
    mode = (uint16_t)(rd_u32(op, OFF_OPEN_FLAGS_MODE) & 0xffffU);
    new_filp = g_filp_open(redir, open_flag, mode);
    redir_task_leave(slot);

    if (sus_kptr_valid(new_filp)) {
        g_filp_close(filp, NULL);
        args->ret = (uint64_t)new_filp;
    }
}

/* Reconstruct mount-relative path from dentry->d_parent chain without VFS locks */
static int build_dentry_relpath(void *dentry, char *out, size_t max_len)
{
    const char *segs[16];
    uint32_t lens[16];
    int nseg = 0, i;
    void *cur = dentry;
    size_t pos = 0;

    while (nseg < 16 && sus_kptr_valid(cur)) {
        void *parent = rd_ptr(cur, OFF_DENTRY_D_PARENT);
        const char *name;
        uint32_t len;

        if (!sus_kptr_valid(parent) || parent == cur)
            break;
        name = (const char *)rd_ptr(cur, OFF_DENTRY_D_NAME_NAME);
        len  = rd_u32(cur, OFF_DENTRY_D_NAME_LEN);
        if (!sus_kptr_valid(name) || len == 0 || len >= 96)
            break;
        segs[nseg] = name;
        lens[nseg] = len;
        nseg++;
        cur = parent;
    }

    if (nseg == 0 || max_len < 2)
        return 0;

    for (i = nseg - 1; i >= 0; i--) {
        if (pos + 1 + lens[i] >= max_len)
            return 0;
        out[pos++] = '/';
        memcpy(out + pos, segs[i], lens[i]);
        pos += lens[i];
    }
    out[pos] = '\0';
    return (int)pos;
}

static int relpath_matches_loop_path(const char *built, const char *loop_full)
{
    const char *p = loop_full;

    if (!built || built[0] != '/' || !loop_full || loop_full[0] != '/')
        return 0;
    if (sus_str_starts_with(built, loop_full)) {
        size_t l = strlen(loop_full);
        if (built[l] == '\0' || built[l] == '/')
            return 1;
    }
    /* Match after 1st mount component (e.g. /data/local/tmp/x -> /local/tmp/x) */
    p++;
    while (*p && *p != '/')
        p++;
    if (*p == '/' && p[1] != '\0' && sus_str_starts_with(built, p)) {
        size_t l = strlen(p);
        if (built[l] == '\0' || built[l] == '/')
            return 1;
    }
    return 0;
}

static void record_loop_dyn_ino(uint32_t dev, uint64_t ino, const char *name, uint32_t nlen)
{
    int i;
    unsigned int slot;

    if (ino == 0 || !name || nlen == 0)
        return;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_LOOP_DYN_INOS; i++) {
        if (g_loop_dyn[i].used && g_loop_dyn[i].ino == ino &&
            (g_loop_dyn[i].dev == dev || g_loop_dyn[i].dev == 0)) {
            sus_unlock(&g_path_lock);
            return;
        }
    }
    slot = g_loop_dyn_next++ % MAX_LOOP_DYN_INOS;
    if (!g_loop_dyn[slot].used)
        g_loop_dyn_count++;
    g_loop_dyn[slot].used = 1;
    g_loop_dyn[slot].dev = dev;
    g_loop_dyn[slot].ino = ino;
    {
        size_t cp = nlen < (sizeof(g_loop_dyn[slot].base) - 1) ? nlen : (sizeof(g_loop_dyn[slot].base) - 1);
        memcpy(g_loop_dyn[slot].base, name, cp);
        g_loop_dyn[slot].base[cp] = '\0';
    }
    sus_unlock(&g_path_lock);
}

static void after_d_instantiate(hook_fargs2_t *args, void *udata)
{
    void *entry = (void *)args->arg0;
    void *inode = (void *)args->arg1;
    void *cur, *as, *sb;
    const char *leaf_name;
    uint32_t leaf_len, dev;
    uint64_t ino;
    char built[SUSFS_MAX_LEN_PATHNAME];
    int depth, i, matched = 0;

    if (__atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!sus_kptr_valid(entry) || !sus_kptr_valid(inode))
        return;

    /* Check 1: ancestor dentry inode matches any registered sus_path_loop dir/file */
    cur = entry;
    for (depth = 0; depth < 16 && sus_kptr_valid(cur); depth++) {
        void *parent = rd_ptr(cur, OFF_DENTRY_D_PARENT);
        void *din = rd_ptr(cur, OFF_DENTRY_D_INODE);
        if (sus_kptr_valid(din)) {
            uint64_t dino = rd_u64(din, OFF_INODE_I_INO);
            void *dsb = rd_ptr(din, OFF_INODE_I_SB);
            uint32_t ddev = sus_kptr_valid(dsb) ? rd_u32(dsb, OFF_SB_S_DEV) : 0U;
            sus_lock(&g_path_lock);
            for (i = 0; i < MAX_SUS_LOOP_PATHS; i++) {
                if (g_loop_paths[i].used && g_loop_paths[i].ino != 0 &&
                    g_loop_paths[i].ino == dino &&
                    (g_loop_paths[i].dev == 0 || ddev == 0 || g_loop_paths[i].dev == ddev)) {
                    matched = 1;
                    break;
                }
            }
            sus_unlock(&g_path_lock);
            if (matched)
                break;
        }
        if (!sus_kptr_valid(parent) || parent == cur)
            break;
        cur = parent;
    }

    /* Check 2: mount-relative path matches sus_path_loop (handles files created after registration) */
    if (!matched && build_dentry_relpath(entry, built, sizeof(built)) > 0) {
        sus_lock(&g_path_lock);
        for (i = 0; i < MAX_SUS_LOOP_PATHS; i++) {
            if (g_loop_paths[i].used && relpath_matches_loop_path(built, g_loop_paths[i].path)) {
                matched = 1;
                break;
            }
        }
        sus_unlock(&g_path_lock);
    }

    if (!matched)
        return;

    as = rd_ptr(inode, OFF_INODE_I_MAPPING);
    if (sus_kptr_valid(as))
        sus_set_as_bit(as, AS_FLAGS_SUS_PATH);

    ino = rd_u64(inode, OFF_INODE_I_INO);
    sb  = rd_ptr(inode, OFF_INODE_I_SB);
    dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;
    leaf_name = (const char *)rd_ptr(entry, OFF_DENTRY_D_NAME_NAME);
    leaf_len  = rd_u32(entry, OFF_DENTRY_D_NAME_LEN);
    if (sus_kptr_valid(leaf_name) && leaf_len > 0 && leaf_len < 96)
        record_loop_dyn_ino(dev, ino, leaf_name, leaf_len);
}

static int copy_user_path(const char __user *upath, char *kbuf, size_t klen)
{
    long n;

    if (!upath)
        return 0;
    n = compat_strncpy_from_user(kbuf, upath, (long)(klen - 1));
    if (n <= 0)
        return 0;
    if ((size_t)n >= klen)
        n = (long)(klen - 1);
    kbuf[n] = '\0';
    return kbuf[0] == '/';
}

static void before_do_sys_open(hook_fargs4_t *args, void *udata)
{
    char kpath[SUSFS_MAX_LEN_PATHNAME];
    char redir[SUSFS_MAX_LEN_PATHNAME];
    int has_p = __atomic_load_n(&g_path_count, __ATOMIC_ACQUIRE) +
                __atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE);
    int has_r = __atomic_load_n(&g_redir_count, __ATOMIC_ACQUIRE);

    if (has_p <= 0 && has_r <= 0)
        return;
    if (!copy_user_path((const char __user *)args->arg1, kpath, sizeof(kpath)))
        return;

    if (has_r > 0 && lookup_open_redirect(kpath, redir, sizeof(redir))) {
        size_t rlen = strlen(redir) + 1;
        void __user *ustk = copy_to_user_stack(redir, (int)rlen);
        if (ustk && (uintptr_t)ustk < 0x800000000000ULL) {
            args->arg1 = (uint64_t)ustk;
            return;
        }
    }

    if (has_p > 0 && should_apply_sus_path_to_current() && is_path_hidden_str(kpath)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ENOENT;
    }
}

static void before_vfs_statx(hook_fargs5_t *args, void *udata)
{
    char kpath[SUSFS_MAX_LEN_PATHNAME];

    if (__atomic_load_n(&g_path_count, __ATOMIC_ACQUIRE) +
        __atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!should_apply_sus_path_to_current())
        return;
    if (!copy_user_path((const char __user *)args->arg1, kpath, sizeof(kpath)))
        return;
    if (is_path_hidden_str(kpath)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ENOENT;
    }
}

static void before_sys_path_arg1(hook_fargs1_t *args, void *udata)
{
    const uint64_t *regs = (const uint64_t *)args->arg0;
    char kpath[SUSFS_MAX_LEN_PATHNAME];

    if (!regs)
        return;
    if (__atomic_load_n(&g_path_count, __ATOMIC_ACQUIRE) +
        __atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!should_apply_sus_path_to_current())
        return;
    if (!copy_user_path((const char __user *)regs[1], kpath, sizeof(kpath)))
        return;
    if (is_path_hidden_str(kpath)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ENOENT;
    }
}

/*
 * Deep VFS hook: closes relative openat(dirfd, "rel"), fstatat(dirfd, "rel"),
 * faccessat(dirfd, "rel"), execve, and symlink traversal bypasses in O(1).
 */
static int check_inode_hidden(void *inode)
{
    void *as, *sb;
    uint64_t ino;
    uint32_t dev;

    if (__atomic_load_n(&g_path_count, __ATOMIC_ACQUIRE) +
        __atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE) <= 0)
        return 0;
    if (!sus_kptr_valid(inode) || !should_apply_sus_path_to_current())
        return 0;

    as = rd_ptr(inode, OFF_INODE_I_MAPPING);
    if (!sus_test_as_bit(as, AS_FLAGS_SUS_PATH))
        return 0;

    ino = rd_u64(inode, OFF_INODE_I_INO);
    sb  = rd_ptr(inode, OFF_INODE_I_SB);
    dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;

    return is_dev_ino_hidden(dev, ino);
}

static void before_inode_permission(hook_fargs2_t *args, void *udata)
{
    if (check_inode_hidden((void *)args->arg0)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ENOENT;
    }
}

static void before_inode_permission2(hook_fargs3_t *args, void *udata)
{
    if (check_inode_hidden((void *)args->arg1)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ENOENT;
    }
}

static void before_filldir_common(hook_fargs6_t *args, void *udata)
{
    const char *name = (const char *)args->arg1;
    int namlen = (int)args->arg2;
    uint64_t ino = (uint64_t)args->arg4;
    int i, hide = 0;

    if (!name || namlen <= 0 || namlen >= 96)
        return;

    /* Check /proc/self/map_files readdir filtering first */
    if (feat_sus_map_should_hide_map_files_entry(name, namlen)) {
        args->skip_origin = 1;
        args->ret = 0;
        return;
    }

    if (__atomic_load_n(&g_path_count, __ATOMIC_ACQUIRE) +
        __atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!should_apply_sus_path_to_current())
        return;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_SUS_PATHS; i++) {
        if (!g_paths[i].used)
            continue;
        if (g_paths[i].ino != 0 && g_paths[i].ino == ino &&
            strncmp(name, g_paths[i].base, (size_t)namlen) == 0 &&
            g_paths[i].base[namlen] == '\0') {
            hide = 1;
            break;
        }
    }
    if (!hide) {
        for (i = 0; i < MAX_SUS_LOOP_PATHS; i++) {
            if (!g_loop_paths[i].used)
                continue;
            if ((g_loop_paths[i].ino == 0 || g_loop_paths[i].ino == ino) &&
                strncmp(name, g_loop_paths[i].base, (size_t)namlen) == 0 &&
                g_loop_paths[i].base[namlen] == '\0') {
                hide = 1;
                break;
            }
        }
    }
    if (!hide && g_loop_dyn_count > 0) {
        for (i = 0; i < MAX_LOOP_DYN_INOS; i++) {
            if (!g_loop_dyn[i].used)
                continue;
            if (g_loop_dyn[i].ino == ino &&
                strncmp(name, g_loop_dyn[i].base, (size_t)namlen) == 0 &&
                g_loop_dyn[i].base[namlen] == '\0') {
                hide = 1;
                break;
            }
        }
    }
    sus_unlock(&g_path_lock);

    if (hide) {
        args->skip_origin = 1;
        args->ret = 0;
    }
}

/* Parse hex integer after "ino:" inside an inotify fdinfo line */
static uint64_t parse_fdinfo_ino(const char *line, size_t len)
{
    size_t i;

    for (i = 0; i + 4 < len; i++) {
        if (line[i] == 'i' && line[i + 1] == 'n' && line[i + 2] == 'o' && line[i + 3] == ':') {
            uint64_t v = 0;
            size_t j = i + 4;
            int got = 0;
            while (j < len) {
                char c = line[j];
                if (c >= '0' && c <= '9')      { v = (v << 4) | (uint64_t)(c - '0'); got = 1; }
                else if (c >= 'a' && c <= 'f') { v = (v << 4) | (uint64_t)(c - 'a' + 10); got = 1; }
                else if (c >= 'A' && c <= 'F') { v = (v << 4) | (uint64_t)(c - 'A' + 10); got = 1; }
                else break;
                j++;
            }
            return got ? v : 0;
        }
    }
    return 0;
}

static void before_inotify_show_fdinfo(hook_fargs2_t *args, void *udata)
{
    void *m = (void *)args->arg0;

    args->local.data0 = 0;
    args->local.data1 = 0;
    if (__atomic_load_n(&g_path_count, __ATOMIC_ACQUIRE) +
        __atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!sus_kptr_valid(m) || !should_apply_sus_path_to_current())
        return;
    args->local.data0 = (uint64_t)m;
    args->local.data1 = rd_u64(m, OFF_SEQ_FILE_COUNT);
}

static void after_inotify_show_fdinfo(hook_fargs2_t *args, void *udata)
{
    void *m = (void *)args->local.data0;
    uint64_t start_cnt = args->local.data1;
    uint64_t end_cnt, rd_pos, wr_pos;
    char *buf;

    if (!m || !sus_kptr_valid(m))
        return;
    buf = (char *)rd_ptr(m, OFF_SEQ_FILE_BUF);
    end_cnt = rd_u64(m, OFF_SEQ_FILE_COUNT);
    if (!sus_kptr_valid(buf) || end_cnt <= start_cnt)
        return;

    rd_pos = start_cnt;
    wr_pos = start_cnt;
    while (rd_pos < end_cnt) {
        uint64_t line_end = rd_pos;
        uint64_t line_len, ino;
        while (line_end < end_cnt && buf[line_end] != '\n')
            line_end++;
        if (line_end < end_cnt)
            line_end++;
        line_len = line_end - rd_pos;
        ino = parse_fdinfo_ino(buf + rd_pos, (size_t)line_len);
        if (ino == 0 || !is_dev_ino_hidden(0U, ino)) {
            if (wr_pos != rd_pos)
                memcpy(buf + wr_pos, buf + rd_pos, (size_t)line_len);
            wr_pos += line_len;
        }
        rd_pos = line_end;
    }
    wr_u64(m, OFF_SEQ_FILE_COUNT, wr_pos);
}

static int add_entry(struct sus_path_entry *arr, int max_n, int *cnt, const char *pathname, int mark_inode)
{
    uint32_t dev = 0;
    uint64_t ino = 0;
    void *as = NULL;
    char norm[SUSFS_MAX_LEN_PATHNAME];
    size_t len;
    int i, slot = -1;

    if (!pathname || pathname[0] != '/')
        return -SUS_EINVAL;

    sus_str_copy(norm, pathname, sizeof(norm));
    len = strlen(norm);
    while (len > 1 && norm[len - 1] == '/')
        norm[--len] = '\0';

    if (mark_inode && sus_resolve_path_dev_ino(norm, &dev, &ino, &as) == 0 && as)
        sus_set_as_bit(as, AS_FLAGS_SUS_PATH);

    sus_lock(&g_path_lock);
    for (i = 0; i < max_n; i++) {
        if (arr[i].used && strcmp(arr[i].path, norm) == 0) {
            arr[i].dev = dev;
            arr[i].ino = ino;
            sus_unlock(&g_path_lock);
            return 0;
        }
        if (!arr[i].used && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        sus_unlock(&g_path_lock);
        return -SUS_ENOSPC;
    }
    arr[slot].used = 1;
    arr[slot].dev = dev;
    arr[slot].ino = ino;
    arr[slot].path_len = len;
    sus_str_copy(arr[slot].path, norm, sizeof(arr[slot].path));
    extract_basename(norm, arr[slot].base, sizeof(arr[slot].base));
    __atomic_fetch_add(cnt, 1, __ATOMIC_RELEASE);
    sus_unlock(&g_path_lock);
    return 0;
}

int feat_add_sus_path(const char *pathname)
{
    int rc = add_entry(g_paths, MAX_SUS_PATHS, &g_path_count, pathname, 1);
    SUS_LOGI("add_sus_path '%s' rc=%d\n", pathname ? pathname : "", rc);
    return rc;
}

int feat_add_sus_path_loop(const char *pathname)
{
    int rc = add_entry(g_loop_paths, MAX_SUS_LOOP_PATHS, &g_loop_count, pathname, 1);
    SUS_LOGI("add_sus_path_loop '%s' rc=%d\n", pathname ? pathname : "", rc);
    return rc;
}

int feat_set_sus_path_uid_filter(const char *app_strings)
{
    int cnt = 0;

    sus_lock(&g_path_lock);
    sus_parse_uid_csv(app_strings, g_path_uid_bitmap, &cnt);
    __atomic_store_n(&g_path_uid_filter_count, cnt, __ATOMIC_RELEASE);
    sus_unlock(&g_path_lock);

    SUS_LOGI("set_sus_path_uid_filter (allowlist) count=%d\n", cnt);
    return 0;
}

int feat_add_open_redirect(const struct st_susfs_open_redirect *req)
{
    uint32_t dev = 0;
    uint64_t ino = 0;
    void *as = NULL;
    int i, slot = -1;

    if (!req || req->target_pathname[0] != '/' || req->redirected_pathname[0] != '/')
        return -SUS_EINVAL;

    if (sus_resolve_path_dev_ino(req->target_pathname, &dev, &ino, &as) == 0 && as)
        sus_set_as_bit(as, AS_FLAGS_OPEN_REDIRECT);

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_OPEN_REDIRECTS; i++) {
        if (g_redirs[i].used && strcmp(g_redirs[i].target, req->target_pathname) == 0) {
            sus_str_copy(g_redirs[i].redirected, req->redirected_pathname, sizeof(g_redirs[i].redirected));
            g_redirs[i].uid_scheme = req->uid_scheme;
            g_redirs[i].dev = dev;
            g_redirs[i].ino = ino;
            sus_unlock(&g_path_lock);
            return 0;
        }
        if (!g_redirs[i].used && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        sus_unlock(&g_path_lock);
        return -SUS_ENOSPC;
    }
    g_redirs[slot].used = 1;
    g_redirs[slot].uid_scheme = req->uid_scheme;
    g_redirs[slot].dev = dev;
    g_redirs[slot].ino = ino;
    sus_str_copy(g_redirs[slot].target, req->target_pathname, sizeof(g_redirs[slot].target));
    sus_str_copy(g_redirs[slot].redirected, req->redirected_pathname, sizeof(g_redirs[slot].redirected));
    __atomic_fetch_add(&g_redir_count, 1, __ATOMIC_RELEASE);
    sus_unlock(&g_path_lock);

    SUS_LOGI("add_open_redirect '%s' -> '%s' scheme=%d ino=%llu\n",
             req->target_pathname, req->redirected_pathname, req->uid_scheme, (unsigned long long)ino);
    return 0;
}

void feat_sus_path_clear(void)
{
    int i;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_SUS_PATHS; i++) g_paths[i].used = 0;
    for (i = 0; i < MAX_SUS_LOOP_PATHS; i++) g_loop_paths[i].used = 0;
    for (i = 0; i < MAX_LOOP_DYN_INOS; i++) g_loop_dyn[i].used = 0;
    for (i = 0; i < MAX_OPEN_REDIRECTS; i++) g_redirs[i].used = 0;
    for (i = 0; i < (int)SUSFS_UID_BITMAP_WORDS; i++) g_path_uid_bitmap[i] = 0ULL;
    g_loop_dyn_count = 0;
    g_loop_dyn_next = 0;
    __atomic_store_n(&g_path_count, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_loop_count, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_redir_count, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_path_uid_filter_count, 0, __ATOMIC_RELEASE);
    sus_unlock(&g_path_lock);
}

int feat_sus_path_count(void)      { return __atomic_load_n(&g_path_count, __ATOMIC_RELAXED); }
int feat_sus_path_loop_count(void) { return __atomic_load_n(&g_loop_count, __ATOMIC_RELAXED); }
int feat_open_redirect_count(void) { return __atomic_load_n(&g_redir_count, __ATOMIC_RELAXED); }

int feat_sus_path_init(void)
{
    int i, ok = 0;

    g_filp_open  = (filp_open_fn_t)kallsyms_lookup_name("filp_open");
    g_filp_close = (filp_close_fn_t)kallsyms_lookup_name("filp_close");

    for (i = 0; i < NUM_PATH_HOOKS; i++) {
        hook_err_t err = HOOK_NO_ERR;
        g_hooks[i] = (void *)kallsyms_lookup_name(g_syms[i]);
        if (!g_hooks[i])
            continue;
        if (i == 0)
            err = hook_wrap4(g_hooks[i], before_do_sys_open, NULL, NULL);
        else if (i == 1)
            err = hook_wrap5(g_hooks[i], before_vfs_statx, NULL, NULL);
        else if (i == 2 || i == 3 || i == 9)
            err = hook_wrap1(g_hooks[i], before_sys_path_arg1, NULL, NULL);
        else if (i >= 4 && i <= 7)
            err = hook_wrap6(g_hooks[i], before_filldir_common, NULL, NULL);
        else if (i == 8)
            err = hook_wrap2(g_hooks[i], before_inode_permission, NULL, NULL);
        else if (i == 10)
            err = hook_wrap2(g_hooks[i], before_inotify_show_fdinfo, after_inotify_show_fdinfo, NULL);
        else if (i == 11)
            err = hook_wrap3(g_hooks[i], before_inode_permission2, NULL, NULL);
        else if (i == 12)
            err = hook_wrap3(g_hooks[i], before_do_filp_open, after_do_filp_open, NULL);
        else if (i == 13 || i == 14)
            err = hook_wrap2(g_hooks[i], NULL, after_d_instantiate, NULL);

        if (err == HOOK_NO_ERR) {
            g_hooked[i] = 1;
            ok++;
        }
    }
    return ok > 0 ? 0 : -1;
}

void feat_sus_path_exit(void)
{
    int i;

    feat_sus_path_clear();
    for (i = NUM_PATH_HOOKS - 1; i >= 0; i--) {
        if (g_hooked[i] && g_hooks[i]) {
            unhook(g_hooks[i]);
            g_hooked[i] = 0;
        }
    }
}
