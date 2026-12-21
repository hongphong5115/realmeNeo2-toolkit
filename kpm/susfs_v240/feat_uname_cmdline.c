/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_uname_cmdline.c - CMD_SUSFS_SET_UNAME & CMD_SUSFS_SET_CMDLINE_OR_BOOTCONFIG
 */
#include "susfs_core.h"

static void *g_newuname_addr = NULL;
static int g_newuname_hooked = 0;
static void *g_cmdline_show_addr = NULL;
static int g_cmdline_show_hooked = 0;
static void *g_version_show_addr = NULL;
static int g_version_show_hooked = 0;
static void *g_uts_sysctl_addr = NULL;
static int g_uts_sysctl_hooked = 0;

static sus_lock_t g_uc_lock = { 0 };
static int g_uname_active = 0;
static char g_uname_release[SUSFS_NEW_UTS_LEN + 1];
static char g_uname_version[SUSFS_NEW_UTS_LEN + 1];

static int g_cmdline_active = 0;
static char g_fake_cmdline[SUSFS_FAKE_CMDLINE_OR_BOOTCONFIG_SIZE];

static void before_sys_newuname(hook_fargs1_t *args, void *udata)
{
    const uint64_t *regs = (const uint64_t *)args->arg0;

    args->local.data0 = 0;
    if (!__atomic_load_n(&g_uname_active, __ATOMIC_ACQUIRE))
        return;
    if (!regs || !sus_is_target_app())
        return;
    args->local.data0 = regs[0]; /* struct new_utsname __user *name */
}

static void after_sys_newuname(hook_fargs1_t *args, void *udata)
{
    uint8_t __user *uuts = (uint8_t __user *)args->local.data0;
    char rel[SUSFS_NEW_UTS_LEN + 1];
    char ver[SUSFS_NEW_UTS_LEN + 1];
    int has_rel, has_ver;

    if (!uuts || (long)args->ret != 0)
        return;

    sus_lock(&g_uc_lock);
    has_rel = g_uname_release[0] != '\0' && strcmp(g_uname_release, "default") != 0;
    has_ver = g_uname_version[0] != '\0' && strcmp(g_uname_version, "default") != 0;
    if (has_rel)
        sus_str_copy(rel, g_uname_release, sizeof(rel));
    if (has_ver)
        sus_str_copy(ver, g_uname_version, sizeof(ver));
    sus_unlock(&g_uc_lock);

    if (has_rel)
        compat_copy_to_user(uuts + OFF_UTS_RELEASE, rel, sizeof(rel));
    if (has_ver)
        compat_copy_to_user(uuts + OFF_UTS_VERSION, ver, sizeof(ver));
}

static size_t append_bytes(char *dst, size_t pos, size_t max_len, const char *src, size_t slen)
{
    size_t n = slen;
    if (pos >= max_len)
        return pos;
    if (pos + n > max_len)
        n = max_len - pos;
    if (n > 0)
        memcpy(dst + pos, src, n);
    return pos + n;
}

static void before_version_proc_show(hook_fargs2_t *args, void *udata)
{
    void *m = (void *)args->arg0;

    args->local.data0 = 0;
    args->local.data1 = 0;
    if (!__atomic_load_n(&g_uname_active, __ATOMIC_ACQUIRE))
        return;
    if (!sus_kptr_valid(m) || !sus_is_target_app())
        return;
    args->local.data0 = (uint64_t)m;
    args->local.data1 = rd_u64(m, OFF_SEQ_FILE_COUNT);
}

static void after_version_proc_show(hook_fargs2_t *args, void *udata)
{
    void *m = (void *)args->local.data0;
    uint64_t start_cnt = args->local.data1;
    uint64_t end_cnt, sz, orig_len;
    char *buf;
    char orig[384], out[384];
    char rel[SUSFS_NEW_UTS_LEN + 1], ver[SUSFS_NEW_UTS_LEN + 1];
    int has_rel, has_ver;
    size_t rel_end = 0, ver_start = 0, ver_end, pos = 0, i;

    if (!m || !sus_kptr_valid(m) || (int)args->ret != 0)
        return;
    buf = (char *)rd_ptr(m, OFF_SEQ_FILE_BUF);
    sz  = rd_u64(m, OFF_SEQ_FILE_SIZE);
    end_cnt = rd_u64(m, OFF_SEQ_FILE_COUNT);
    if (!sus_kptr_valid(buf) || end_cnt <= start_cnt || end_cnt > sz)
        return;

    orig_len = end_cnt - start_cnt;
    if (orig_len < 16 || orig_len >= sizeof(orig))
        return;

    sus_lock(&g_uc_lock);
    has_rel = g_uname_release[0] != '\0' && strcmp(g_uname_release, "default") != 0;
    has_ver = g_uname_version[0] != '\0' && strcmp(g_uname_version, "default") != 0;
    if (has_rel)
        sus_str_copy(rel, g_uname_release, sizeof(rel));
    if (has_ver)
        sus_str_copy(ver, g_uname_version, sizeof(ver));
    sus_unlock(&g_uc_lock);

    if (!has_rel && !has_ver)
        return;

    memcpy(orig, buf + start_cnt, (size_t)orig_len);
    orig[orig_len] = '\0';
    if (!sus_str_starts_with(orig, "Linux version "))
        return;

    for (i = 14; i < (size_t)orig_len; i++) {
        if (orig[i] == ' ') {
            rel_end = i;
            break;
        }
    }
    if (rel_end <= 14)
        return;

    for (i = rel_end; i < (size_t)orig_len; i++) {
        if (orig[i] == '#') {
            ver_start = i;
            break;
        }
    }
    if (ver_start == 0) {
        for (i = rel_end; i + 2 < (size_t)orig_len; i++) {
            if (orig[i] == ')' && orig[i + 1] == ' ')
                ver_start = i + 2;
        }
    }
    if (ver_start < rel_end)
        return;

    ver_end = (size_t)orig_len;
    while (ver_end > ver_start && (orig[ver_end - 1] == '\n' || orig[ver_end - 1] == '\r'))
        ver_end--;

    pos = append_bytes(out, pos, sizeof(out) - 2, "Linux version ", 14);
    if (has_rel)
        pos = append_bytes(out, pos, sizeof(out) - 2, rel, strlen(rel));
    else
        pos = append_bytes(out, pos, sizeof(out) - 2, orig + 14, rel_end - 14);
    pos = append_bytes(out, pos, sizeof(out) - 2, orig + rel_end, ver_start - rel_end);
    if (has_ver)
        pos = append_bytes(out, pos, sizeof(out) - 2, ver, strlen(ver));
    else
        pos = append_bytes(out, pos, sizeof(out) - 2, orig + ver_start, ver_end - ver_start);
    out[pos++] = '\n';

    if (start_cnt + pos < sz) {
        memcpy(buf + start_cnt, out, pos);
        wr_u64(m, OFF_SEQ_FILE_COUNT, start_cnt + pos);
    }
}

/* proc_do_uts_string(table, write, buffer, lenp, ppos) -> /proc/sys/kernel/{osrelease,version} */
static void before_proc_do_uts_string(hook_fargs5_t *args, void *udata)
{
    void *table = (void *)args->arg0;
    int write = (int)args->arg1;
    uint8_t __user *ubuf = (uint8_t __user *)args->arg2;
    size_t *lenp = (size_t *)args->arg3;
    long long *ppos = (long long *)args->arg4;
    const char *procname;
    char val[SUSFS_NEW_UTS_LEN + 4];
    int want_rel = 0, want_ver = 0, active = 0;
    size_t vlen, req_len, cp;
    long long pos;

    if (write || !__atomic_load_n(&g_uname_active, __ATOMIC_ACQUIRE))
        return;
    if (!ubuf || !sus_kptr_valid(table) || !sus_kptr_valid(lenp) || !sus_kptr_valid(ppos))
        return;
    if (!sus_is_target_app())
        return;

    procname = (const char *)rd_ptr(table, OFF_CTL_TABLE_PROCNAME);
    if (!sus_kptr_valid(procname))
        return;
    if (strcmp(procname, "osrelease") == 0)
        want_rel = 1;
    else if (strcmp(procname, "version") == 0)
        want_ver = 1;
    else
        return;

    val[0] = '\0';
    sus_lock(&g_uc_lock);
    if (want_rel && g_uname_release[0] != '\0' && strcmp(g_uname_release, "default") != 0) {
        sus_str_copy(val, g_uname_release, SUSFS_NEW_UTS_LEN + 1);
        active = 1;
    } else if (want_ver && g_uname_version[0] != '\0' && strcmp(g_uname_version, "default") != 0) {
        sus_str_copy(val, g_uname_version, SUSFS_NEW_UTS_LEN + 1);
        active = 1;
    }
    sus_unlock(&g_uc_lock);

    if (!active)
        return;

    vlen = strlen(val);
    val[vlen++] = '\n';

    pos = *ppos;
    req_len = *lenp;
    if (pos < 0 || (uint64_t)pos >= (uint64_t)vlen || req_len == 0) {
        *lenp = 0;
        args->skip_origin = 1;
        args->ret = 0;
        return;
    }

    cp = vlen - (size_t)pos;
    if (cp > req_len)
        cp = req_len;

    compat_copy_to_user(ubuf, val + pos, (int)cp);
    *lenp = cp;
    *ppos = pos + (long long)cp;
    args->skip_origin = 1;
    args->ret = 0;
}

static void before_cmdline_proc_show(hook_fargs2_t *args, void *udata)
{
    void *m = (void *)args->arg0;

    if (!__atomic_load_n(&g_cmdline_active, __ATOMIC_ACQUIRE))
        return;
    if (!m || !g_seq_puts || !g_seq_putc)
        return;
    if (!sus_is_target_app())
        return;

    sus_lock(&g_uc_lock);
    if (g_fake_cmdline[0] != '\0') {
        g_seq_puts(m, g_fake_cmdline);
        g_seq_putc(m, '\n');
        args->skip_origin = 1;
        args->ret = 0;
    }
    sus_unlock(&g_uc_lock);
}

int feat_set_uname(const struct st_susfs_uname *req)
{
    int active;

    if (!req)
        return -SUS_EINVAL;

    sus_lock(&g_uc_lock);
    sus_str_copy(g_uname_release, req->release, sizeof(g_uname_release));
    sus_str_copy(g_uname_version, req->version, sizeof(g_uname_version));
    active = (g_uname_release[0] != '\0' && strcmp(g_uname_release, "default") != 0) ||
             (g_uname_version[0] != '\0' && strcmp(g_uname_version, "default") != 0);
    __atomic_store_n(&g_uname_active, active, __ATOMIC_RELEASE);
    sus_unlock(&g_uc_lock);

    SUS_LOGI("set_uname active=%d release='%s' version='%s'\n",
             active, g_uname_release, g_uname_version);
    return 0;
}

int feat_set_cmdline(const struct st_susfs_spoof_cmdline_or_bootconfig *req)
{
    int active;

    if (!req)
        return -SUS_EINVAL;

    sus_lock(&g_uc_lock);
    sus_str_copy(g_fake_cmdline, req->fake_cmdline_or_bootconfig, sizeof(g_fake_cmdline));
    /* Trim trailing newlines so seq_putc adds exactly one */
    {
        size_t len = strlen(g_fake_cmdline);
        while (len > 0 && (g_fake_cmdline[len - 1] == '\n' || g_fake_cmdline[len - 1] == '\r'))
            g_fake_cmdline[--len] = '\0';
        active = (len > 0);
    }
    __atomic_store_n(&g_cmdline_active, active, __ATOMIC_RELEASE);
    sus_unlock(&g_uc_lock);

    SUS_LOGI("set_cmdline active=%d len=%lu\n", active, (unsigned long)strlen(g_fake_cmdline));
    return 0;
}

void feat_uname_cmdline_clear(void)
{
    sus_lock(&g_uc_lock);
    g_uname_release[0] = '\0';
    g_uname_version[0] = '\0';
    g_fake_cmdline[0] = '\0';
    __atomic_store_n(&g_uname_active, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_cmdline_active, 0, __ATOMIC_RELEASE);
    sus_unlock(&g_uc_lock);
}

int feat_uname_is_set(void)
{
    return __atomic_load_n(&g_uname_active, __ATOMIC_RELAXED);
}

int feat_cmdline_is_set(void)
{
    return __atomic_load_n(&g_cmdline_active, __ATOMIC_RELAXED);
}

int feat_uname_cmdline_init(void)
{
    g_newuname_addr = (void *)kallsyms_lookup_name("__arm64_sys_newuname");
    if (g_newuname_addr &&
        hook_wrap1(g_newuname_addr, before_sys_newuname, after_sys_newuname, NULL) == HOOK_NO_ERR)
        g_newuname_hooked = 1;

    g_cmdline_show_addr = (void *)kallsyms_lookup_name("cmdline_proc_show");
    if (g_cmdline_show_addr &&
        hook_wrap2(g_cmdline_show_addr, before_cmdline_proc_show, NULL, NULL) == HOOK_NO_ERR)
        g_cmdline_show_hooked = 1;

    g_version_show_addr = (void *)kallsyms_lookup_name("version_proc_show");
    if (g_version_show_addr &&
        hook_wrap2(g_version_show_addr, before_version_proc_show, after_version_proc_show, NULL) == HOOK_NO_ERR)
        g_version_show_hooked = 1;

    g_uts_sysctl_addr = (void *)kallsyms_lookup_name("proc_do_uts_string");
    if (g_uts_sysctl_addr &&
        hook_wrap5(g_uts_sysctl_addr, before_proc_do_uts_string, NULL, NULL) == HOOK_NO_ERR)
        g_uts_sysctl_hooked = 1;

    return (g_newuname_hooked && g_cmdline_show_hooked) ? 0 : -1;
}

void feat_uname_cmdline_exit(void)
{
    __atomic_store_n(&g_uname_active, 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&g_cmdline_active, 0, __ATOMIC_SEQ_CST);
    if (g_uts_sysctl_hooked && g_uts_sysctl_addr) {
        unhook(g_uts_sysctl_addr);
        g_uts_sysctl_hooked = 0;
    }
    if (g_version_show_hooked && g_version_show_addr) {
        unhook(g_version_show_addr);
        g_version_show_hooked = 0;
    }
    if (g_cmdline_show_hooked && g_cmdline_show_addr) {
        unhook(g_cmdline_show_addr);
        g_cmdline_show_hooked = 0;
    }
    if (g_newuname_hooked && g_newuname_addr) {
        unhook(g_newuname_addr);
        g_newuname_hooked = 0;
    }
}
