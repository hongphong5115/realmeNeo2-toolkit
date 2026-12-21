/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_sus_kstat.c - CMD_SUSFS_ADD_SUS_KSTAT, UPDATE_SUS_KSTAT, ADD_SUS_KSTAT_STATICALLY
 * Hooks vfs_getattr_nosec to spoof struct kstat fields for target apps.
 */
#include "susfs_core.h"

#define MAX_SUS_KSTATS 128

struct sus_kstat_entry {
    int used;
    uint32_t target_dev;
    uint64_t target_ino;
    struct st_susfs_sus_kstat info;
};

typedef int (*vfs_getattr_nosec_fn_t)(const void *path, void *stat, uint32_t req_mask, unsigned int flags);
static vfs_getattr_nosec_fn_t g_vfs_getattr_nosec = NULL;

static void *g_getattr_addr = NULL;
static int g_getattr_hooked = 0;

static sus_lock_t g_kstat_lock = { 0 };
static struct sus_kstat_entry g_kstats[MAX_SUS_KSTATS];
static int g_kstat_count = 0;

static void before_vfs_getattr_nosec(hook_fargs4_t *args, void *udata)
{
    args->local.data0 = 0;
    args->local.data1 = 0;

    if (__atomic_load_n(&g_kstat_count, __ATOMIC_ACQUIRE) <= 0)
        return;
    if (!sus_is_target_app())
        return;

    args->local.data0 = args->arg0; /* const struct path *path */
    args->local.data1 = args->arg1; /* struct kstat *stat */
}

static void after_vfs_getattr_nosec(hook_fargs4_t *args, void *udata)
{
    const void *path = (const void *)args->local.data0;
    void *stat = (void *)args->local.data1;
    void *dentry, *inode, *sb;
    uint32_t dev;
    uint64_t ino;
    struct st_susfs_sus_kstat copy;
    int i, found = 0;

    if (!path || !stat || (int)args->ret != 0)
        return;
    if (!sus_kptr_valid(path) || !sus_kptr_valid(stat))
        return;

    dentry = rd_ptr(path, OFF_PATH_DENTRY);
    if (!sus_kptr_valid(dentry))
        return;
    inode = rd_ptr(dentry, OFF_DENTRY_D_INODE);
    if (!sus_kptr_valid(inode))
        return;

    ino = rd_u64(inode, OFF_INODE_I_INO);
    sb  = rd_ptr(inode, OFF_INODE_I_SB);
    dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;

    sus_lock(&g_kstat_lock);
    for (i = 0; i < MAX_SUS_KSTATS; i++) {
        if (g_kstats[i].used && g_kstats[i].target_ino == ino &&
            (g_kstats[i].target_dev == 0 || g_kstats[i].target_dev == dev)) {
            memcpy(&copy, &g_kstats[i].info, sizeof(copy));
            found = 1;
            break;
        }
    }
    sus_unlock(&g_kstat_lock);

    if (!found)
        return;

    if (copy.flags & KSTAT_SPOOF_INO)
        wr_u64(stat, OFF_KSTAT_INO, (uint64_t)copy.spoofed_ino);
    if (copy.flags & KSTAT_SPOOF_DEV)
        wr_u32(stat, OFF_KSTAT_DEV, (uint32_t)copy.spoofed_dev);
    if (copy.flags & KSTAT_SPOOF_NLINK)
        wr_u32(stat, OFF_KSTAT_NLINK, (uint32_t)copy.spoofed_nlink);
    if (copy.flags & KSTAT_SPOOF_SIZE)
        wr_u64(stat, OFF_KSTAT_SIZE, (uint64_t)copy.spoofed_size);
    if (copy.flags & KSTAT_SPOOF_ATIME_TV_SEC)
        wr_u64(stat, OFF_KSTAT_ATIME_SEC, (uint64_t)copy.spoofed_atime_tv_sec);
    if (copy.flags & KSTAT_SPOOF_ATIME_TV_NSEC)
        wr_u64(stat, OFF_KSTAT_ATIME_NSEC, (uint64_t)copy.spoofed_atime_tv_nsec);
    if (copy.flags & KSTAT_SPOOF_MTIME_TV_SEC)
        wr_u64(stat, OFF_KSTAT_MTIME_SEC, (uint64_t)copy.spoofed_mtime_tv_sec);
    if (copy.flags & KSTAT_SPOOF_MTIME_TV_NSEC)
        wr_u64(stat, OFF_KSTAT_MTIME_NSEC, (uint64_t)copy.spoofed_mtime_tv_nsec);
    if (copy.flags & KSTAT_SPOOF_CTIME_TV_SEC)
        wr_u64(stat, OFF_KSTAT_CTIME_SEC, (uint64_t)copy.spoofed_ctime_tv_sec);
    if (copy.flags & KSTAT_SPOOF_CTIME_TV_NSEC)
        wr_u64(stat, OFF_KSTAT_CTIME_NSEC, (uint64_t)copy.spoofed_ctime_tv_nsec);
    if (copy.flags & KSTAT_SPOOF_BLOCKS)
        wr_u64(stat, OFF_KSTAT_BLOCKS, (uint64_t)copy.spoofed_blocks);
    if (copy.flags & KSTAT_SPOOF_BLKSIZE)
        wr_u32(stat, OFF_KSTAT_BLKSIZE, (uint32_t)copy.spoofed_blksize);
}

static int snapshot_real_kstat(const char *pathname, struct st_susfs_sus_kstat *dst, uint32_t *out_dev, uint64_t *out_ino)
{
    uint64_t path_buf[4] = { 0 };
    uint8_t kstat_buf[160];
    void *dentry, *inode, *sb, *as;

    if (!g_kern_path || !g_path_put || !g_vfs_getattr_nosec)
        return -SUS_EINVAL;
    if (g_kern_path(pathname, 1U, path_buf) != 0)
        return -SUS_ENOENT;

    memset(kstat_buf, 0, sizeof(kstat_buf));
    if (g_vfs_getattr_nosec(path_buf, kstat_buf, 0x0fffU, 0U) != 0) {
        g_path_put(path_buf);
        return -SUS_ENOENT;
    }

    dentry = rd_ptr(path_buf, OFF_PATH_DENTRY);
    inode  = sus_kptr_valid(dentry) ? rd_ptr(dentry, OFF_DENTRY_D_INODE) : NULL;
    sb     = sus_kptr_valid(inode)  ? rd_ptr(inode, OFF_INODE_I_SB) : NULL;
    as     = sus_kptr_valid(inode)  ? rd_ptr(inode, OFF_INODE_I_MAPPING) : NULL;
    if (!sus_kptr_valid(inode)) {
        g_path_put(path_buf);
        return -SUS_ENOENT;
    }

    if (as)
        sus_set_as_bit(as, AS_FLAGS_SUS_KSTAT);

    *out_ino = rd_u64(inode, OFF_INODE_I_INO);
    *out_dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;

    dst->target_ino            = (unsigned long)*out_ino;
    dst->spoofed_ino           = (unsigned long)rd_u64(kstat_buf, OFF_KSTAT_INO);
    dst->spoofed_dev           = (unsigned long)rd_u32(kstat_buf, OFF_KSTAT_DEV);
    dst->spoofed_nlink         = (unsigned int)rd_u32(kstat_buf, OFF_KSTAT_NLINK);
    dst->spoofed_size          = (long long)rd_u64(kstat_buf, OFF_KSTAT_SIZE);
    dst->spoofed_atime_tv_sec  = (long)rd_u64(kstat_buf, OFF_KSTAT_ATIME_SEC);
    dst->spoofed_atime_tv_nsec = (unsigned long)rd_u64(kstat_buf, OFF_KSTAT_ATIME_NSEC);
    dst->spoofed_mtime_tv_sec  = (long)rd_u64(kstat_buf, OFF_KSTAT_MTIME_SEC);
    dst->spoofed_mtime_tv_nsec = (unsigned long)rd_u64(kstat_buf, OFF_KSTAT_MTIME_NSEC);
    dst->spoofed_ctime_tv_sec  = (long)rd_u64(kstat_buf, OFF_KSTAT_CTIME_SEC);
    dst->spoofed_ctime_tv_nsec = (unsigned long)rd_u64(kstat_buf, OFF_KSTAT_CTIME_NSEC);
    dst->spoofed_blocks        = (long long)rd_u64(kstat_buf, OFF_KSTAT_BLOCKS);
    dst->spoofed_blksize       = (unsigned long)rd_u32(kstat_buf, OFF_KSTAT_BLKSIZE);

    g_path_put(path_buf);
    return 0;
}

int feat_add_sus_kstat(struct st_susfs_sus_kstat *req)
{
    struct st_susfs_sus_kstat snap;
    uint32_t dev = 0;
    uint64_t ino = 0;
    int i, slot = -1, rc;

    if (!req || req->target_pathname[0] != '/')
        return -SUS_EINVAL;

    memset(&snap, 0, sizeof(snap));
    sus_str_copy(snap.target_pathname, req->target_pathname, sizeof(snap.target_pathname));
    rc = snapshot_real_kstat(req->target_pathname, &snap, &dev, &ino);
    if (rc != 0)
        return rc;
    snap.flags = req->flags ? req->flags : 0x0FF3; /* KSTAT_AUTO_SPOOF default */

    sus_lock(&g_kstat_lock);
    for (i = 0; i < MAX_SUS_KSTATS; i++) {
        if (g_kstats[i].used && strcmp(g_kstats[i].info.target_pathname, req->target_pathname) == 0) {
            g_kstats[i].target_dev = dev;
            g_kstats[i].target_ino = ino;
            memcpy(&g_kstats[i].info, &snap, sizeof(snap));
            sus_unlock(&g_kstat_lock);
            return 0;
        }
        if (!g_kstats[i].used && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        sus_unlock(&g_kstat_lock);
        return -SUS_ENOSPC;
    }
    g_kstats[slot].used = 1;
    g_kstats[slot].target_dev = dev;
    g_kstats[slot].target_ino = ino;
    memcpy(&g_kstats[slot].info, &snap, sizeof(snap));
    __atomic_fetch_add(&g_kstat_count, 1, __ATOMIC_RELEASE);
    sus_unlock(&g_kstat_lock);

    SUS_LOGI("add_sus_kstat '%s' ino=%llu\n", req->target_pathname, (unsigned long long)ino);
    return 0;
}

int feat_update_sus_kstat(struct st_susfs_sus_kstat *req)
{
    uint32_t new_dev = 0;
    uint64_t new_ino = 0;
    void *as = NULL;
    int i, found = 0;

    if (!req || req->target_pathname[0] != '/')
        return -SUS_EINVAL;
    if (sus_resolve_path_dev_ino(req->target_pathname, &new_dev, &new_ino, &as) != 0)
        return -SUS_ENOENT;
    if (as)
        sus_set_as_bit(as, AS_FLAGS_SUS_KSTAT);

    sus_lock(&g_kstat_lock);
    for (i = 0; i < MAX_SUS_KSTATS; i++) {
        if (g_kstats[i].used && strcmp(g_kstats[i].info.target_pathname, req->target_pathname) == 0) {
            g_kstats[i].target_dev = new_dev;
            g_kstats[i].target_ino = new_ino;
            g_kstats[i].info.target_ino = (unsigned long)new_ino;
            /*
             * Simonpunk v2.4.0 update semantics:
             * - update_sus_kstat: flags omits SIZE|BLOCKS (0x0BF7) so current size/blocks show
             * - update_sus_kstat_full_clone: flags = 0x0FFF keeps all 12 original stat fields
             */
            g_kstats[i].info.flags = req->flags ? req->flags : (0x0FFF & ~(KSTAT_SPOOF_SIZE | KSTAT_SPOOF_BLOCKS));
            found = 1;
            break;
        }
    }
    sus_unlock(&g_kstat_lock);

    SUS_LOGI("update_sus_kstat '%s' new_ino=%llu found=%d\n",
             req->target_pathname, (unsigned long long)new_ino, found);
    return found ? 0 : -SUS_ENOENT;
}

int feat_add_sus_kstat_statically(struct st_susfs_sus_kstat *req)
{
    uint32_t dev = 0;
    uint64_t ino = 0;
    void *as = NULL;
    int i, slot = -1;

    if (!req || req->target_pathname[0] != '/')
        return -SUS_EINVAL;

    if (sus_resolve_path_dev_ino(req->target_pathname, &dev, &ino, &as) != 0)
        return -SUS_ENOENT;
    if (as)
        sus_set_as_bit(as, AS_FLAGS_SUS_KSTAT);

    req->is_statically = 1;
    req->target_ino = (unsigned long)ino;
    if (req->flags == 0)
        req->flags = 0x0FFF;

    sus_lock(&g_kstat_lock);
    for (i = 0; i < MAX_SUS_KSTATS; i++) {
        if (g_kstats[i].used && strcmp(g_kstats[i].info.target_pathname, req->target_pathname) == 0) {
            g_kstats[i].target_dev = dev;
            g_kstats[i].target_ino = ino;
            memcpy(&g_kstats[i].info, req, sizeof(*req));
            sus_unlock(&g_kstat_lock);
            return 0;
        }
        if (!g_kstats[i].used && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        sus_unlock(&g_kstat_lock);
        return -SUS_ENOSPC;
    }
    g_kstats[slot].used = 1;
    g_kstats[slot].target_dev = dev;
    g_kstats[slot].target_ino = ino;
    memcpy(&g_kstats[slot].info, req, sizeof(*req));
    __atomic_fetch_add(&g_kstat_count, 1, __ATOMIC_RELEASE);
    sus_unlock(&g_kstat_lock);

    SUS_LOGI("add_sus_kstat_statically '%s' ino=%llu->%lu\n",
             req->target_pathname, (unsigned long long)ino, req->spoofed_ino);
    return 0;
}

void feat_sus_kstat_clear(void)
{
    int i;

    sus_lock(&g_kstat_lock);
    for (i = 0; i < MAX_SUS_KSTATS; i++)
        g_kstats[i].used = 0;
    __atomic_store_n(&g_kstat_count, 0, __ATOMIC_RELEASE);
    sus_unlock(&g_kstat_lock);
}

int feat_sus_kstat_count(void)
{
    return __atomic_load_n(&g_kstat_count, __ATOMIC_RELAXED);
}

int feat_sus_kstat_init(void)
{
    g_getattr_addr = (void *)kallsyms_lookup_name("vfs_getattr_nosec");
    g_vfs_getattr_nosec = (vfs_getattr_nosec_fn_t)g_getattr_addr;
    if (g_getattr_addr &&
        hook_wrap4(g_getattr_addr, before_vfs_getattr_nosec, after_vfs_getattr_nosec, NULL) == HOOK_NO_ERR) {
        g_getattr_hooked = 1;
        return 0;
    }
    return -1;
}

void feat_sus_kstat_exit(void)
{
    feat_sus_kstat_clear();
    if (g_getattr_hooked && g_getattr_addr) {
        unhook(g_getattr_addr);
        g_getattr_hooked = 0;
    }
}
