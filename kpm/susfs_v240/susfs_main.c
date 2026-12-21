/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * susfs_v240.kpm - Clean-room Simonpunk SuSFS v2.4.0 KPM for RMX3370RU (4.19.157-perf+ APatch)
 */
#include "susfs_core.h"

KPM_NAME("susfs_v240");
KPM_VERSION("2.4.0");
KPM_LICENSE("GPL v2");
KPM_AUTHOR("hongphong5115");
KPM_DESCRIPTION("Clean-room Simonpunk SuSFS v2.4.0 KPM for RMX3370 4.19.157 APatch");

arch_copy_from_user_fn_t g_copy_from_user = NULL;
kern_path_fn_t g_kern_path = NULL;
path_put_fn_t g_path_put = NULL;
d_path_fn_t g_d_path = NULL;
seq_puts_fn_t g_seq_puts = NULL;
seq_putc_fn_t g_seq_putc = NULL;

int g_susfs_log = 0;
int g_uid_mode = SUSFS_UID_MODE_NON_SU_APP;

static void *g_reboot_addr = NULL;
static int g_reboot_hooked = 0;
static sus_lock_t g_cmd_lock = { 0 };

/* Static scratch union for large UAPI payloads (avoids 16KB kernel stack overflow) */
static union {
    struct st_susfs_sus_path sus_path;
    struct st_susfs_sus_path_uid_filter path_uid_filter;
    struct st_susfs_hide_sus_mnts_for_non_su_procs hide_mnts;
    struct st_susfs_sus_kstat kstat;
    struct st_susfs_uname uname;
    struct st_susfs_log log;
    struct st_susfs_spoof_cmdline_or_bootconfig cmdline;
    struct st_susfs_open_redirect open_redir;
    struct st_susfs_sus_map sus_map;
    struct st_susfs_priority_uid_filter prio_uid_filter;
    struct st_susfs_avc_log_spoofing avc;
    struct st_susfs_enabled_features features;
    struct st_susfs_variant variant;
    struct st_susfs_version version;
    struct st_susfs_kpm_uid_mode uid_mode;
} g_uapi_buf;

int sus_str_contains(const char *hay, const char *needle)
{
    size_t i, j;

    if (!hay || !needle || !needle[0])
        return 0;
    for (i = 0; hay[i] != '\0'; i++) {
        if (hay[i] != needle[0])
            continue;
        for (j = 1; needle[j] != '\0' && hay[i + j] == needle[j]; j++)
            ;
        if (needle[j] == '\0')
            return 1;
    }
    return 0;
}

int sus_str_starts_with(const char *str, const char *prefix)
{
    if (!str || !prefix)
        return 0;
    while (*prefix) {
        if (*str++ != *prefix++)
            return 0;
    }
    return 1;
}

void sus_str_copy(char *dst, const char *src, size_t max_len)
{
    size_t i = 0;

    if (!dst || max_len == 0)
        return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (i + 1 < max_len && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

int sus_copy_from_user(void *to, const void __user *from, unsigned long n)
{
    if (!g_copy_from_user || !to || !from || n == 0)
        return -SUS_EFAULT;
    return g_copy_from_user(to, from, n) == 0 ? 0 : -SUS_EFAULT;
}

int sus_is_target_app(void)
{
    uid_t raw = current_uid();
    unsigned int app_id = (unsigned int)(raw % 100000U);

    if (app_id < SUSFS_UID_FILTER_MIN_UID)
        return 0;
    if (__atomic_load_n(&g_uid_mode, __ATOMIC_RELAXED) == SUSFS_UID_MODE_EXCLUDE_ONLY) {
        if (app_id >= 90000U && app_id <= 99999U)
            return 1;
        return get_ap_mod_exclude(raw) != 0;
    }
    /* Default APatch policy: non-SU app UIDs >= 10000 (including isolated 90000..99999) */
    return is_su_allow_uid(raw) == 0;
}

int sus_resolve_path_dev_ino(const char *pathname, uint32_t *out_dev, uint64_t *out_ino, void **out_as)
{
    uint64_t path_buf[4] = { 0, 0, 0, 0 }; /* struct path = 16 bytes */
    void *dentry, *inode, *sb, *as;

    if (!g_kern_path || !g_path_put || !pathname || pathname[0] != '/')
        return -SUS_EINVAL;
    if (g_kern_path(pathname, 1U /* LOOKUP_FOLLOW */, path_buf) != 0)
        return -SUS_ENOENT;

    dentry = rd_ptr(path_buf, OFF_PATH_DENTRY);
    if (!sus_kptr_valid(dentry)) {
        g_path_put(path_buf);
        return -SUS_ENOENT;
    }
    inode = rd_ptr(dentry, OFF_DENTRY_D_INODE);
    if (!sus_kptr_valid(inode)) {
        g_path_put(path_buf);
        return -SUS_ENOENT;
    }
    sb = rd_ptr(inode, OFF_INODE_I_SB);
    as = rd_ptr(inode, OFF_INODE_I_MAPPING);

    if (out_ino)
        *out_ino = rd_u64(inode, OFF_INODE_I_INO);
    if (out_dev)
        *out_dev = sus_kptr_valid(sb) ? rd_u32(sb, OFF_SB_S_DEV) : 0U;
    if (out_as)
        *out_as = sus_kptr_valid(as) ? as : NULL;

    g_path_put(path_buf);
    return 0;
}

void sus_set_as_bit(void *as_ptr, int bit)
{
    uint64_t *flags_p;
    uint64_t mask;

    if (!sus_kptr_valid(as_ptr) || bit < 32 || bit > 62)
        return;
    flags_p = (uint64_t *)((uint8_t *)as_ptr + OFF_AS_FLAGS);
    mask = 1ULL << (unsigned int)bit;
    __atomic_fetch_or(flags_p, mask, __ATOMIC_RELEASE);
}

int sus_test_as_bit(void *as_ptr, int bit)
{
    uint64_t flags;

    if (!sus_kptr_valid(as_ptr) || bit < 32 || bit > 62)
        return 0;
    flags = __atomic_load_n((uint64_t *)((uint8_t *)as_ptr + OFF_AS_FLAGS), __ATOMIC_ACQUIRE);
    return (flags & (1ULL << (unsigned int)bit)) != 0;
}

void sus_parse_uid_csv(const char *csv, uint64_t *bitmap, int *out_count)
{
    size_t i;
    int cnt = 0;
    const char *p = csv;

    for (i = 0; i < SUSFS_UID_BITMAP_WORDS; i++)
        bitmap[i] = 0ULL;

    if (!p || !p[0] || !strcmp(p, "clear") || !strcmp(p, "none")) {
        if (out_count)
            *out_count = 0;
        return;
    }

    while (*p) {
        unsigned long val = 0;
        int has_digit = 0;

        while (*p && (*p < '0' || *p > '9'))
            p++;
        while (*p >= '0' && *p <= '9') {
            val = val * 10UL + (unsigned long)(*p - '0');
            has_digit = 1;
            p++;
        }
        if (has_digit) {
            unsigned int app_id = (unsigned int)(val % 100000UL);
            if (app_id >= SUSFS_UID_FILTER_MIN_UID && app_id <= SUSFS_UID_FILTER_MAX_UID) {
                unsigned int idx = app_id - SUSFS_UID_FILTER_MIN_UID;
                uint64_t mask = 1ULL << (idx & 63U);
                if (!(bitmap[idx >> 6] & mask)) {
                    bitmap[idx >> 6] |= mask;
                    cnt++;
                }
            }
        }
    }

    if (out_count)
        *out_count = cnt;
}

int sus_uid_in_bitmap(const uint64_t *bitmap, uint32_t uid)
{
    unsigned int app_id = (unsigned int)(uid % 100000U);
    unsigned int idx;

    if (app_id < SUSFS_UID_FILTER_MIN_UID || app_id > SUSFS_UID_FILTER_MAX_UID)
        return 0;
    idx = app_id - SUSFS_UID_FILTER_MIN_UID;
    return (bitmap[idx >> 6] & (1ULL << (idx & 63U))) != 0;
}

static void fill_enabled_features(char *buf, size_t max_len)
{
    static const char feats[] =
        "CONFIG_KSU_SUSFS_SUS_PATH\n"
        "CONFIG_KSU_SUSFS_SUS_MOUNT\n"
        "CONFIG_KSU_SUSFS_SUS_KSTAT\n"
        "CONFIG_KSU_SUSFS_SPOOF_UNAME\n"
        "CONFIG_KSU_SUSFS_ENABLE_LOG\n"
        "CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS\n"
        "CONFIG_KSU_SUSFS_SPOOF_CMDLINE_OR_BOOTCONFIG\n"
        "CONFIG_KSU_SUSFS_OPEN_REDIRECT\n"
        "CONFIG_KSU_SUSFS_SUS_MAP\n"
        "CONFIG_KSU_SUSFS_PRIORITY_UID_FILTER\n";

    sus_str_copy(buf, feats, max_len);
}

static void before_sys_reboot(hook_fargs1_t *args, void *udata)
{
    const uint64_t *regs = (const uint64_t *)args->arg0;
    uint32_t magic1, magic2, cmd;
    void __user *uarg;
    int rc = 0;

    if (!regs)
        return;

    magic1 = (uint32_t)regs[0];
    magic2 = (uint32_t)regs[1];
    if (magic1 != KSU_INSTALL_MAGIC1 || magic2 != SUSFS_MAGIC)
        return;

    /* Root-only supercall gate */
    if (current_uid() != 0)
        return;

    cmd = (uint32_t)regs[2];
    uarg = (void __user *)regs[3];

    /* Intercept before real reboot(2) so the device NEVER reboots! */
    args->skip_origin = 1;
    args->ret = 0;

    if (!uarg && cmd != CMD_SUSFS_KPM_CLEAR_ALL) {
        args->ret = (uint64_t)-SUS_EINVAL;
        return;
    }

    sus_lock(&g_cmd_lock);

    switch (cmd) {
    case CMD_SUSFS_SHOW_VERSION:
        sus_str_copy(g_uapi_buf.version.susfs_version, SUSFS_VERSION_STR,
                     sizeof(g_uapi_buf.version.susfs_version));
        g_uapi_buf.version.err = 0;
        compat_copy_to_user(uarg, &g_uapi_buf.version, sizeof(g_uapi_buf.version));
        break;

    case CMD_SUSFS_SHOW_VARIANT:
        sus_str_copy(g_uapi_buf.variant.susfs_variant, SUSFS_VARIANT_STR,
                     sizeof(g_uapi_buf.variant.susfs_variant));
        g_uapi_buf.variant.err = 0;
        compat_copy_to_user(uarg, &g_uapi_buf.variant, sizeof(g_uapi_buf.variant));
        break;

    case CMD_SUSFS_SHOW_ENABLED_FEATURES:
        fill_enabled_features(g_uapi_buf.features.enabled_features,
                              sizeof(g_uapi_buf.features.enabled_features));
        g_uapi_buf.features.err = 0;
        compat_copy_to_user(uarg, &g_uapi_buf.features, sizeof(g_uapi_buf.features));
        break;

    case CMD_SUSFS_ENABLE_LOG:
        if (sus_copy_from_user(&g_uapi_buf.log, uarg, sizeof(g_uapi_buf.log)) == 0) {
            __atomic_store_n(&g_susfs_log, g_uapi_buf.log.enabled ? 1 : 0, __ATOMIC_SEQ_CST);
            g_uapi_buf.log.err = 0;
            compat_copy_to_user(uarg, &g_uapi_buf.log, sizeof(g_uapi_buf.log));
        }
        break;

    case CMD_SUSFS_SET_UNAME:
        if (sus_copy_from_user(&g_uapi_buf.uname, uarg, sizeof(g_uapi_buf.uname)) == 0) {
            g_uapi_buf.uname.release[SUSFS_NEW_UTS_LEN] = '\0';
            g_uapi_buf.uname.version[SUSFS_NEW_UTS_LEN] = '\0';
            g_uapi_buf.uname.err = feat_set_uname(&g_uapi_buf.uname);
            compat_copy_to_user(uarg, &g_uapi_buf.uname, sizeof(g_uapi_buf.uname));
        }
        break;

    case CMD_SUSFS_SET_CMDLINE_OR_BOOTCONFIG:
        if (sus_copy_from_user(&g_uapi_buf.cmdline, uarg, sizeof(g_uapi_buf.cmdline)) == 0) {
            g_uapi_buf.cmdline.fake_cmdline_or_bootconfig[SUSFS_FAKE_CMDLINE_OR_BOOTCONFIG_SIZE - 1] = '\0';
            g_uapi_buf.cmdline.err = feat_set_cmdline(&g_uapi_buf.cmdline);
            compat_copy_to_user(uarg, &g_uapi_buf.cmdline, sizeof(g_uapi_buf.cmdline));
        }
        break;

    case CMD_SUSFS_ADD_SUS_PATH:
        if (sus_copy_from_user(&g_uapi_buf.sus_path, uarg, sizeof(g_uapi_buf.sus_path)) == 0) {
            g_uapi_buf.sus_path.target_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.sus_path.err = feat_add_sus_path(g_uapi_buf.sus_path.target_pathname);
            compat_copy_to_user(uarg, &g_uapi_buf.sus_path, sizeof(g_uapi_buf.sus_path));
        }
        break;

    case CMD_SUSFS_ADD_SUS_PATH_LOOP:
        if (sus_copy_from_user(&g_uapi_buf.sus_path, uarg, sizeof(g_uapi_buf.sus_path)) == 0) {
            g_uapi_buf.sus_path.target_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.sus_path.err = feat_add_sus_path_loop(g_uapi_buf.sus_path.target_pathname);
            compat_copy_to_user(uarg, &g_uapi_buf.sus_path, sizeof(g_uapi_buf.sus_path));
        }
        break;

    case CMD_SUSFS_SET_SUS_PATH_UID_FILTER:
        if (sus_copy_from_user(&g_uapi_buf.path_uid_filter, uarg, sizeof(g_uapi_buf.path_uid_filter)) == 0) {
            g_uapi_buf.path_uid_filter.app_strings[SUSFS_APP_STR_BUF_SIZE - 1] = '\0';
            g_uapi_buf.path_uid_filter.err = feat_set_sus_path_uid_filter(g_uapi_buf.path_uid_filter.app_strings);
            compat_copy_to_user(uarg, &g_uapi_buf.path_uid_filter, sizeof(g_uapi_buf.path_uid_filter));
        }
        break;

    case CMD_SUSFS_ADD_OPEN_REDIRECT:
        if (sus_copy_from_user(&g_uapi_buf.open_redir, uarg, sizeof(g_uapi_buf.open_redir)) == 0) {
            g_uapi_buf.open_redir.target_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.open_redir.redirected_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.open_redir.err = feat_add_open_redirect(&g_uapi_buf.open_redir);
            compat_copy_to_user(uarg, &g_uapi_buf.open_redir, sizeof(g_uapi_buf.open_redir));
        }
        break;

    case CMD_SUSFS_ADD_SUS_MAP:
        if (sus_copy_from_user(&g_uapi_buf.sus_map, uarg, sizeof(g_uapi_buf.sus_map)) == 0) {
            g_uapi_buf.sus_map.target_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.sus_map.err = feat_add_sus_map(g_uapi_buf.sus_map.target_pathname);
            compat_copy_to_user(uarg, &g_uapi_buf.sus_map, sizeof(g_uapi_buf.sus_map));
        }
        break;

    case CMD_SUSFS_ADD_SUS_KSTAT:
        if (sus_copy_from_user(&g_uapi_buf.kstat, uarg, sizeof(g_uapi_buf.kstat)) == 0) {
            g_uapi_buf.kstat.target_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.kstat.err = feat_add_sus_kstat(&g_uapi_buf.kstat);
            compat_copy_to_user(uarg, &g_uapi_buf.kstat, sizeof(g_uapi_buf.kstat));
        }
        break;

    case CMD_SUSFS_UPDATE_SUS_KSTAT:
        if (sus_copy_from_user(&g_uapi_buf.kstat, uarg, sizeof(g_uapi_buf.kstat)) == 0) {
            g_uapi_buf.kstat.target_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.kstat.err = feat_update_sus_kstat(&g_uapi_buf.kstat);
            compat_copy_to_user(uarg, &g_uapi_buf.kstat, sizeof(g_uapi_buf.kstat));
        }
        break;

    case CMD_SUSFS_ADD_SUS_KSTAT_STATICALLY:
        if (sus_copy_from_user(&g_uapi_buf.kstat, uarg, sizeof(g_uapi_buf.kstat)) == 0) {
            g_uapi_buf.kstat.target_pathname[SUSFS_MAX_LEN_PATHNAME - 1] = '\0';
            g_uapi_buf.kstat.err = feat_add_sus_kstat_statically(&g_uapi_buf.kstat);
            compat_copy_to_user(uarg, &g_uapi_buf.kstat, sizeof(g_uapi_buf.kstat));
        }
        break;

    case CMD_SUSFS_HIDE_SUS_MNTS_FOR_NON_SU_PROCS:
        if (sus_copy_from_user(&g_uapi_buf.hide_mnts, uarg, sizeof(g_uapi_buf.hide_mnts)) == 0) {
            g_uapi_buf.hide_mnts.err = feat_set_hide_sus_mnts(g_uapi_buf.hide_mnts.enabled ? 1 : 0);
            compat_copy_to_user(uarg, &g_uapi_buf.hide_mnts, sizeof(g_uapi_buf.hide_mnts));
        }
        break;

    case CMD_SUSFS_ENABLE_AVC_LOG_SPOOFING:
        if (sus_copy_from_user(&g_uapi_buf.avc, uarg, sizeof(g_uapi_buf.avc)) == 0) {
            g_uapi_buf.avc.err = feat_set_avc_spoof(g_uapi_buf.avc.enabled ? 1 : 0);
            compat_copy_to_user(uarg, &g_uapi_buf.avc, sizeof(g_uapi_buf.avc));
        }
        break;

    case CMD_SUSFS_SET_PRIORITY_UID_FILTER:
        if (sus_copy_from_user(&g_uapi_buf.prio_uid_filter, uarg, sizeof(g_uapi_buf.prio_uid_filter)) == 0) {
            g_uapi_buf.prio_uid_filter.app_strings[SUSFS_APP_STR_BUF_SIZE - 1] = '\0';
            g_uapi_buf.prio_uid_filter.err = feat_set_priority_uid_filter(g_uapi_buf.prio_uid_filter.app_strings);
            compat_copy_to_user(uarg, &g_uapi_buf.prio_uid_filter, sizeof(g_uapi_buf.prio_uid_filter));
        }
        break;

    case CMD_SUSFS_KPM_CLEAR_ALL:
        feat_sus_path_clear();
        feat_sus_map_clear();
        feat_sus_kstat_clear();
        feat_priority_uid_clear();
        feat_uname_cmdline_clear();
        break;

    case CMD_SUSFS_KPM_SET_UID_MODE:
        if (sus_copy_from_user(&g_uapi_buf.uid_mode, uarg, sizeof(g_uapi_buf.uid_mode)) == 0) {
            int m = g_uapi_buf.uid_mode.mode ? SUSFS_UID_MODE_EXCLUDE_ONLY : SUSFS_UID_MODE_NON_SU_APP;
            __atomic_store_n(&g_uid_mode, m, __ATOMIC_SEQ_CST);
            g_uapi_buf.uid_mode.err = 0;
            compat_copy_to_user(uarg, &g_uapi_buf.uid_mode, sizeof(g_uapi_buf.uid_mode));
        }
        break;

    default:
        rc = -SUS_EINVAL;
        break;
    }

    sus_unlock(&g_cmd_lock);
    args->ret = (uint64_t)rc;
}

static long susfs_kpm_init(const char *args, const char *event, void *__user reserved)
{
    int ok = 0;

    g_copy_from_user = (arch_copy_from_user_fn_t)kallsyms_lookup_name("__arch_copy_from_user");
    g_kern_path      = (kern_path_fn_t)kallsyms_lookup_name("kern_path");
    g_path_put       = (path_put_fn_t)kallsyms_lookup_name("path_put");
    g_d_path         = (d_path_fn_t)kallsyms_lookup_name("d_path");
    g_seq_puts       = (seq_puts_fn_t)kallsyms_lookup_name("seq_puts");
    g_seq_putc       = (seq_putc_fn_t)kallsyms_lookup_name("seq_putc");

    g_reboot_addr = (void *)kallsyms_lookup_name("__arm64_sys_reboot");
    if (!g_reboot_addr) {
        pr_err("susfs_kpm: __arm64_sys_reboot not found\n");
        return -1;
    }

    if (hook_wrap1(g_reboot_addr, before_sys_reboot, NULL, NULL) != HOOK_NO_ERR) {
        pr_err("susfs_kpm: failed to hook __arm64_sys_reboot\n");
        return -1;
    }
    g_reboot_hooked = 1;

    if (feat_uname_cmdline_init() == 0) ok++;
    if (feat_priority_uid_init() == 0)  ok++;
    if (feat_avc_spoof_init() == 0)     ok++;
    if (feat_sus_path_init() == 0)      ok++;
    if (feat_sus_map_init() == 0)       ok++;
    if (feat_sus_kstat_init() == 0)     ok++;
    if (feat_sus_mount_init() == 0)     ok++;

    pr_info("susfs_kpm: v2.4.0 loaded (subsystems=%d/7, uid_mode=%d)\n", ok, g_uid_mode);
    return 0;
}

static long susfs_kpm_control0(const char *args, char *__user out_msg, int outlen)
{
    char msg[240];
    int len;

    if (args) {
        if (!strcmp(args, "log 1"))
            __atomic_store_n(&g_susfs_log, 1, __ATOMIC_SEQ_CST);
        else if (!strcmp(args, "log 0"))
            __atomic_store_n(&g_susfs_log, 0, __ATOMIC_SEQ_CST);
        else if (!strcmp(args, "uid_mode non_su"))
            __atomic_store_n(&g_uid_mode, SUSFS_UID_MODE_NON_SU_APP, __ATOMIC_SEQ_CST);
        else if (!strcmp(args, "uid_mode exclude"))
            __atomic_store_n(&g_uid_mode, SUSFS_UID_MODE_EXCLUDE_ONLY, __ATOMIC_SEQ_CST);
        else if (!strcmp(args, "clear_all")) {
            sus_lock(&g_cmd_lock);
            feat_sus_path_clear();
            feat_sus_map_clear();
            feat_sus_kstat_clear();
            feat_priority_uid_clear();
            feat_uname_cmdline_clear();
            sus_unlock(&g_cmd_lock);
        }
    }

    len = snprintf(msg, sizeof(msg),
                   "v2.4.0 mode=%d log=%d path=%d loop=%d redir=%d map=%d kstat=%d mnt=%d avc=%d prio=%d uname=%d cmd=%d",
                   __atomic_load_n(&g_uid_mode, __ATOMIC_RELAXED),
                   __atomic_load_n(&g_susfs_log, __ATOMIC_RELAXED),
                   feat_sus_path_count(),
                   feat_sus_path_loop_count(),
                   feat_open_redirect_count(),
                   feat_sus_map_count(),
                   feat_sus_kstat_count(),
                   feat_get_hide_sus_mnts(),
                   feat_get_avc_spoof(),
                   feat_priority_uid_count(),
                   feat_uname_is_set(),
                   feat_cmdline_is_set());

    pr_info("susfs_kpm: %s\n", msg);

    if (out_msg && outlen > 0 && len > 0) {
        int copy_len = len + 1;
        if (copy_len > outlen)
            copy_len = outlen;
        compat_copy_to_user(out_msg, msg, copy_len);
    }
    return 0;
}

static long susfs_kpm_exit(void *__user reserved)
{
    feat_sus_mount_exit();
    feat_sus_kstat_exit();
    feat_sus_map_exit();
    feat_sus_path_exit();
    feat_avc_spoof_exit();
    feat_priority_uid_exit();
    feat_uname_cmdline_exit();

    if (g_reboot_hooked && g_reboot_addr) {
        unhook(g_reboot_addr);
        g_reboot_hooked = 0;
    }

    pr_info("susfs_kpm: v2.4.0 unloaded cleanly\n");
    return 0;
}

KPM_INIT(susfs_kpm_init);
KPM_CTL0(susfs_kpm_control0);
KPM_EXIT(susfs_kpm_exit);
