/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_sus_path.c - CMD_SUSFS_ADD_SUS_PATH, CMD_SUSFS_ADD_SUS_PATH_LOOP,
 *                   CMD_SUSFS_SET_SUS_PATH_UID_FILTER, CMD_SUSFS_ADD_OPEN_REDIRECT
 */
#include "susfs_core.h"

#define MAX_SUS_PATHS       128
#define MAX_SUS_LOOP_PATHS  64
#define MAX_OPEN_REDIRECTS  32

struct sus_path_entry {
    int used;
    uint32_t dev;
    uint64_t ino;
    char path[SUSFS_MAX_LEN_PATHNAME];
    char base[96];
    size_t path_len;
};

struct open_redir_entry {
    int used;
    int uid_scheme;
    char target[SUSFS_MAX_LEN_PATHNAME];
    char redirected[SUSFS_MAX_LEN_PATHNAME];
};

static sus_lock_t g_path_lock = { 0 };
static struct sus_path_entry g_paths[MAX_SUS_PATHS];
static int g_path_count = 0;

static struct sus_path_entry g_loop_paths[MAX_SUS_LOOP_PATHS];
static int g_loop_count = 0;

static uint64_t g_path_uid_bitmap[SUSFS_UID_BITMAP_WORDS];
static int g_path_uid_filter_count = 0;

static struct open_redir_entry g_redirs[MAX_OPEN_REDIRECTS];
static int g_redir_count = 0;

static void *g_hooks[8] = { NULL };
static int g_hooked[8] = { 0 };
static const char *g_syms[8] = {
    "do_sys_open",
    "vfs_statx",
    "__arm64_sys_faccessat",
    "__arm64_sys_readlinkat",
    "filldir64",
    "filldir",
    "compat_filldir",
    "compat_fillonedir",
};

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

static int should_apply_sus_path_to_current(void)
{
    int fcnt;

    if (!sus_is_target_app())
        return 0;
    fcnt = __atomic_load_n(&g_path_uid_filter_count, __ATOMIC_ACQUIRE);
    if (fcnt > 0)
        return sus_uid_in_bitmap(g_path_uid_bitmap, (uint32_t)current_uid());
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

static void before_filldir_common(hook_fargs6_t *args, void *udata)
{
    const char *name = (const char *)args->arg1;
    int namlen = (int)args->arg2;
    uint64_t ino = (uint64_t)args->arg4;
    int i, hide = 0;

    if (__atomic_load_n(&g_path_count, __ATOMIC_ACQUIRE) +
        __atomic_load_n(&g_loop_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!name || namlen <= 0 || namlen >= 96)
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
            if (strncmp(name, g_loop_paths[i].base, (size_t)namlen) == 0 &&
                g_loop_paths[i].base[namlen] == '\0') {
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
    int rc = add_entry(g_loop_paths, MAX_SUS_LOOP_PATHS, &g_loop_count, pathname, 0);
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

    SUS_LOGI("set_sus_path_uid_filter count=%d\n", cnt);
    return 0;
}

int feat_add_open_redirect(const struct st_susfs_open_redirect *req)
{
    int i, slot = -1;

    if (!req || req->target_pathname[0] != '/' || req->redirected_pathname[0] != '/')
        return -SUS_EINVAL;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_OPEN_REDIRECTS; i++) {
        if (g_redirs[i].used && strcmp(g_redirs[i].target, req->target_pathname) == 0) {
            sus_str_copy(g_redirs[i].redirected, req->redirected_pathname, sizeof(g_redirs[i].redirected));
            g_redirs[i].uid_scheme = req->uid_scheme;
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
    sus_str_copy(g_redirs[slot].target, req->target_pathname, sizeof(g_redirs[slot].target));
    sus_str_copy(g_redirs[slot].redirected, req->redirected_pathname, sizeof(g_redirs[slot].redirected));
    __atomic_fetch_add(&g_redir_count, 1, __ATOMIC_RELEASE);
    sus_unlock(&g_path_lock);

    SUS_LOGI("add_open_redirect '%s' -> '%s' scheme=%d\n",
             req->target_pathname, req->redirected_pathname, req->uid_scheme);
    return 0;
}

void feat_sus_path_clear(void)
{
    int i;

    sus_lock(&g_path_lock);
    for (i = 0; i < MAX_SUS_PATHS; i++) g_paths[i].used = 0;
    for (i = 0; i < MAX_SUS_LOOP_PATHS; i++) g_loop_paths[i].used = 0;
    for (i = 0; i < MAX_OPEN_REDIRECTS; i++) g_redirs[i].used = 0;
    for (i = 0; i < (int)SUSFS_UID_BITMAP_WORDS; i++) g_path_uid_bitmap[i] = 0ULL;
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

    for (i = 0; i < 8; i++) {
        hook_err_t err = HOOK_NO_ERR;
        g_hooks[i] = (void *)kallsyms_lookup_name(g_syms[i]);
        if (!g_hooks[i])
            continue;
        if (i == 0)
            err = hook_wrap4(g_hooks[i], before_do_sys_open, NULL, NULL);
        else if (i == 1)
            err = hook_wrap5(g_hooks[i], before_vfs_statx, NULL, NULL);
        else if (i == 2 || i == 3)
            err = hook_wrap1(g_hooks[i], before_sys_path_arg1, NULL, NULL);
        else
            err = hook_wrap6(g_hooks[i], before_filldir_common, NULL, NULL);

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
    for (i = 7; i >= 0; i--) {
        if (g_hooked[i] && g_hooks[i]) {
            unhook(g_hooks[i]);
            g_hooked[i] = 0;
        }
    }
}
