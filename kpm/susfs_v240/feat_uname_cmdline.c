/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_uname_cmdline.c - CMD_SUSFS_SET_UNAME & CMD_SUSFS_SET_CMDLINE_OR_BOOTCONFIG
 */
#include "susfs_core.h"

static void *g_newuname_addr = NULL;
static int g_newuname_hooked = 0;
static void *g_cmdline_show_addr = NULL;
static int g_cmdline_show_hooked = 0;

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

    return (g_newuname_hooked && g_cmdline_show_hooked) ? 0 : -1;
}

void feat_uname_cmdline_exit(void)
{
    __atomic_store_n(&g_uname_active, 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&g_cmdline_active, 0, __ATOMIC_SEQ_CST);
    if (g_cmdline_show_hooked && g_cmdline_show_addr) {
        unhook(g_cmdline_show_addr);
        g_cmdline_show_hooked = 0;
    }
    if (g_newuname_hooked && g_newuname_addr) {
        unhook(g_newuname_addr);
        g_newuname_hooked = 0;
    }
}
