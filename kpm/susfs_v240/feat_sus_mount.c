/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_sus_mount.c - CMD_SUSFS_HIDE_SUS_MNTS_FOR_NON_SU_PROCS
 * Filters suspicious mounts from /proc/pid/mounts, mountinfo, and mountstats.
 */
#include "susfs_core.h"

static void *g_mnt_addrs[3] = { NULL, NULL, NULL };
static int g_mnt_hooked[3] = { 0, 0, 0 };
static const char *g_mnt_syms[3] = {
    "show_vfsmnt",
    "show_mountinfo",
    "show_vfsstat",
};

/* Simonpunk v2.4.0 default = 0 so Zygisk sees mounts in post-fs-data; enabled in service stage */
static int g_hide_sus_mnts = 0;

static int devname_is_suspicious(const char *dev)
{
    if (!sus_kptr_valid(dev))
        return 0;
    if (strcmp(dev, "KSU") == 0 ||
        strcmp(dev, "APatch") == 0 ||
        strcmp(dev, "magisk") == 0 ||
        sus_str_contains(dev, "/data/adb") ||
        sus_str_contains(dev, "/debug_ramdisk") ||
        sus_str_contains(dev, "susfs"))
        return 1;
    return 0;
}

static int dentry_chain_is_suspicious(void *dentry)
{
    void *cur = dentry;
    int depth;
    int saw_adb = 0;
    int saw_modules = 0;
    int saw_dex2oat = 0;

    for (depth = 0; depth < 12 && sus_kptr_valid(cur); depth++) {
        void *parent = rd_ptr(cur, OFF_DENTRY_D_PARENT);
        const char *name = (const char *)rd_ptr(cur, OFF_DENTRY_D_NAME_NAME);
        uint32_t len = rd_u32(cur, OFF_DENTRY_D_NAME_LEN);

        if (sus_kptr_valid(name) && len > 0 && len < 96) {
            char seg[96];
            uint32_t n = len < (sizeof(seg) - 1) ? len : (uint32_t)(sizeof(seg) - 1);
            memcpy(seg, name, n);
            seg[n] = '\0';

            if (sus_str_contains(seg, "debug_ramdisk") ||
                sus_str_contains(seg, "zygisk") ||
                sus_str_contains(seg, "magisk") ||
                sus_str_contains(seg, "apatch") ||
                sus_str_contains(seg, "susfs") ||
                sus_str_contains(seg, "lsposed") ||
                strcmp(seg, "ksu") == 0)
                return 1;

            if (strcmp(seg, "adb") == 0)
                saw_adb = 1;
            else if (strcmp(seg, "modules") == 0)
                saw_modules = 1;
            else if (sus_str_starts_with(seg, "dex2oat"))
                saw_dex2oat = 1;
        }

        if (!sus_kptr_valid(parent) || parent == cur)
            break;
        cur = parent;
    }

    if (saw_adb && (saw_modules || saw_dex2oat))
        return 1;

    return 0;
}

static int mount_is_suspicious(void *vfsmnt)
{
    uint8_t *mnt;
    const char *devname;
    void *mnt_root;
    void *mp_dentry;
    int mnt_id;

    if (!__atomic_load_n(&g_hide_sus_mnts, __ATOMIC_ACQUIRE))
        return 0;
    if (!sus_kptr_valid(vfsmnt) || !sus_is_target_app())
        return 0;

    mnt = (uint8_t *)vfsmnt - OFF_MOUNT_MNT;
    if (!sus_kptr_valid(mnt))
        return 0;

    mnt_id = (int)rd_u32(mnt, OFF_MOUNT_MNT_ID);
    if (mnt_id >= 100000)
        return 1;

    devname = (const char *)rd_ptr(mnt, OFF_MOUNT_MNT_DEVNAME);
    if (devname_is_suspicious(devname))
        return 1;

    /* Walk vfsmnt->mnt_root to catch bind-mounts from /data/adb/modules/... (e.g. zygisk dex2oat) */
    mnt_root = rd_ptr(vfsmnt, OFF_VFSMOUNT_MNT_ROOT);
    if (dentry_chain_is_suspicious(mnt_root))
        return 1;

    mp_dentry = rd_ptr(mnt, OFF_MOUNT_MNT_MOUNTPOINT);
    if (dentry_chain_is_suspicious(mp_dentry))
        return 1;

    return 0;
}

static void before_show_mnt(hook_fargs2_t *args, void *udata)
{
    if (mount_is_suspicious((void *)args->arg1)) {
        args->skip_origin = 1;
        args->ret = 0;
    }
}

int feat_set_hide_sus_mnts(int enabled)
{
    __atomic_store_n(&g_hide_sus_mnts, enabled ? 1 : 0, __ATOMIC_SEQ_CST);
    SUS_LOGI("hide_sus_mnts_for_non_su_procs=%d\n", enabled ? 1 : 0);
    return 0;
}

int feat_get_hide_sus_mnts(void)
{
    return __atomic_load_n(&g_hide_sus_mnts, __ATOMIC_RELAXED);
}

int feat_sus_mount_init(void)
{
    int i, ok = 0;

    for (i = 0; i < 3; i++) {
        g_mnt_addrs[i] = (void *)kallsyms_lookup_name(g_mnt_syms[i]);
        if (g_mnt_addrs[i] &&
            hook_wrap2(g_mnt_addrs[i], before_show_mnt, NULL, NULL) == HOOK_NO_ERR) {
            g_mnt_hooked[i] = 1;
            ok++;
        }
    }
    return ok == 3 ? 0 : -1;
}

void feat_sus_mount_exit(void)
{
    int i;

    __atomic_store_n(&g_hide_sus_mnts, 0, __ATOMIC_SEQ_CST);
    for (i = 2; i >= 0; i--) {
        if (g_mnt_hooked[i] && g_mnt_addrs[i]) {
            unhook(g_mnt_addrs[i]);
            g_mnt_hooked[i] = 0;
        }
    }
}
