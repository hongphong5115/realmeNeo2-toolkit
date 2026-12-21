/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * selinux_hide.kpm - Standalone SELinux root-framework context oracle & policyload hider
 * Targets stock RMX3370RU Linux 4.19.157-perf+ with APatch / KernelPatch 0.14.0.
 */
#include <common.h>
#include <compiler.h>
#include <hook.h>
#include <kallsyms.h>
#include <kpmodule.h>
#include <kputils.h>
#include <linux/kernel.h>
#include <linux/printk.h>
#include <linux/string.h>

#include "selinux_hide_uapi.h"

KPM_NAME("selinux_hide");
KPM_VERSION("1.0.0");
KPM_LICENSE("GPL v2");
KPM_AUTHOR("APatch Modules Team");
KPM_DESCRIPTION("For APatch hide dirty selinux rules.");

extern int is_su_allow_uid(uid_t uid);

typedef unsigned long (*arch_copy_from_user_fn_t)(void *to, const void __user *from, unsigned long n);
static arch_copy_from_user_fn_t g_copy_from_user = NULL;

#define SEHIDE_EINVAL 22
#define SEHIDE_EFAULT 14

static int g_enabled = 0;
static unsigned int g_blocked_count = 0;

static void *g_reboot_addr = NULL;
static int g_reboot_hooked = 0;

#define NUM_SE_HOOKS 6
static void *g_se_addrs[NUM_SE_HOOKS] = { NULL };
static int g_se_hooked[NUM_SE_HOOKS] = { 0 };
static const char *g_se_syms[NUM_SE_HOOKS] = {
    "security_context_to_sid",          /* 0: 5 args */
    "security_context_to_sid_force",    /* 1: 4 args */
    "security_context_to_sid_default",  /* 2: 6 args */
    "security_setprocattr",             /* 3: 3 args (no overlap with APatch built-in selinux_setprocattr) */
    "selinux_inode_setxattr",           /* 4: 5 args */
    "selinux_status_update_policyload", /* 5: 2 args */
};

static inline int kptr_ok(const void *p)
{
    uintptr_t a = (uintptr_t)p;
    return a >= 0xffffff8000000000ULL && a < 0xfffffffffffff000ULL;
}

static int is_target_app(void)
{
    uid_t raw = current_uid();
    unsigned int app_id = (unsigned int)(raw % 100000U);

    if (app_id < 10000U)
        return 0;
    return is_su_allow_uid(raw) == 0;
}

static int str_has(const char *hay, const char *needle)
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

static int ctx_is_root_framework(const char *ctx, size_t len)
{
    char buf[192];
    size_t n;

    if (!kptr_ok(ctx) || len == 0)
        return 0;
    n = len < (sizeof(buf) - 1) ? len : (sizeof(buf) - 1);
    memcpy(buf, ctx, n);
    buf[n] = '\0';

    if (str_has(buf, ":magisk:") ||
        str_has(buf, ":magisk_file:") ||
        str_has(buf, ":xposed_data:") ||
        str_has(buf, ":xposed_file:") ||
        str_has(buf, ":lsposed_file:") ||
        str_has(buf, ":ksu:") ||
        str_has(buf, ":ksu_file:") ||
        str_has(buf, ":adbroot:") ||
        str_has(buf, ":su:") ||
        str_has(buf, ":apatch:") ||
        str_has(buf, ":zygisk:") ||
        str_has(buf, ":zygisk_file:"))
        return 1;

    return 0;
}

static int should_block_ctx(const char *ctx, size_t len)
{
    if (!__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE))
        return 0;
    if (!is_target_app())
        return 0;
    if (ctx_is_root_framework(ctx, len)) {
        __atomic_fetch_add(&g_blocked_count, 1U, __ATOMIC_RELAXED);
        return 1;
    }
    return 0;
}

/* security_context_to_sid(state, scontext, scontext_len, sid, gfp) */
static void before_ctx_to_sid5(hook_fargs5_t *args, void *udata)
{
    if (should_block_ctx((const char *)args->arg1, (size_t)args->arg2)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SEHIDE_EINVAL;
    }
}

/* security_context_to_sid_force(state, scontext, scontext_len, sid) */
static void before_ctx_to_sid4(hook_fargs4_t *args, void *udata)
{
    if (should_block_ctx((const char *)args->arg1, (size_t)args->arg2)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SEHIDE_EINVAL;
    }
}

/* security_context_to_sid_default(state, scontext, scontext_len, sid, def_sid, gfp) */
static void before_ctx_to_sid6(hook_fargs6_t *args, void *udata)
{
    if (should_block_ctx((const char *)args->arg1, (size_t)args->arg2)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SEHIDE_EINVAL;
    }
}

/* selinux_setprocattr(name, value, size) & sel_write_context/access(file, buf, size) */
static void before_ctx_arg1_len2(hook_fargs3_t *args, void *udata)
{
    if (should_block_ctx((const char *)args->arg1, (size_t)args->arg2)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SEHIDE_EINVAL;
    }
}

/* selinux_inode_setxattr(dentry, name, value, size, flags) */
static void before_inode_setxattr(hook_fargs5_t *args, void *udata)
{
    if (should_block_ctx((const char *)args->arg2, (size_t)args->arg3)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SEHIDE_EINVAL;
    }
}

/* selinux_status_update_policyload(state, seqno) */
static void before_status_policyload(hook_fargs2_t *args, void *udata)
{
    int seqno = (int)args->arg1;

    if (!__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE))
        return;
    if (seqno > 0) {
        args->skip_origin = 1;
        args->ret = 0;
    }
}

static unsigned int count_active_hooks(void)
{
    unsigned int n = 0;
    int i;
    for (i = 0; i < NUM_SE_HOOKS; i++)
        if (g_se_hooked[i]) n++;
    return n;
}

static void before_sys_reboot(hook_fargs1_t *args, void *udata)
{
    const uint64_t *regs = (const uint64_t *)args->arg0;
    uint32_t m1, m2, cmd;
    void __user *uarg;
    struct st_sehide_status st;

    if (!regs)
        return;
    m1 = (uint32_t)regs[0];
    m2 = (uint32_t)regs[1];
    if (m1 != SEHIDE_MAGIC1 || m2 != SEHIDE_MAGIC2)
        return;
    if (current_uid() != 0)
        return;

    cmd = (uint32_t)regs[2];
    uarg = (void __user *)regs[3];

    args->skip_origin = 1;
    args->ret = 0;

    if (!uarg) {
        args->ret = (uint64_t)-SEHIDE_EINVAL;
        return;
    }

    memset(&st, 0, sizeof(st));

    switch (cmd) {
    case CMD_SEHIDE_GET_STATUS:
        st.enabled = (unsigned char)__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE);
        st.hooks_active = count_active_hooks();
        st.blocked_count = __atomic_load_n(&g_blocked_count, __ATOMIC_RELAXED);
        st.err = 0;
        compat_copy_to_user(uarg, &st, sizeof(st));
        break;

    case CMD_SEHIDE_SET_ENABLED:
        if (g_copy_from_user && g_copy_from_user(&st, uarg, sizeof(st)) == 0) {
            __atomic_store_n(&g_enabled, st.enabled ? 1 : 0, __ATOMIC_SEQ_CST);
            st.enabled = (unsigned char)__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE);
            st.hooks_active = count_active_hooks();
            st.blocked_count = __atomic_load_n(&g_blocked_count, __ATOMIC_RELAXED);
            st.err = 0;
            compat_copy_to_user(uarg, &st, sizeof(st));
        } else {
            args->ret = (uint64_t)-SEHIDE_EFAULT;
        }
        break;

    default:
        args->ret = (uint64_t)-SEHIDE_EINVAL;
        break;
    }
}

static long sehide_init(const char *args, const char *event, void *__user reserved)
{
    int i, ok = 0;

    g_copy_from_user = (arch_copy_from_user_fn_t)kallsyms_lookup_name("__arch_copy_from_user");
    g_reboot_addr = (void *)kallsyms_lookup_name("__arm64_sys_reboot");
    if (!g_reboot_addr || hook_wrap1(g_reboot_addr, before_sys_reboot, NULL, NULL) != HOOK_NO_ERR) {
        pr_err("selinux_hide: failed to hook __arm64_sys_reboot\n");
        return -1;
    }
    g_reboot_hooked = 1;

    for (i = 0; i < NUM_SE_HOOKS; i++) {
        hook_err_t err = HOOK_NO_ERR;
        g_se_addrs[i] = (void *)kallsyms_lookup_name(g_se_syms[i]);
        if (!g_se_addrs[i])
            continue;
        switch (i) {
        case 0: err = hook_wrap5(g_se_addrs[i], before_ctx_to_sid5, NULL, NULL); break;
        case 1: err = hook_wrap4(g_se_addrs[i], before_ctx_to_sid4, NULL, NULL); break;
        case 2: err = hook_wrap6(g_se_addrs[i], before_ctx_to_sid6, NULL, NULL); break;
        case 3: err = hook_wrap3(g_se_addrs[i], before_ctx_arg1_len2, NULL, NULL); break;
        case 4: err = hook_wrap5(g_se_addrs[i], before_inode_setxattr, NULL, NULL); break;
        case 5: err = hook_wrap2(g_se_addrs[i], before_status_policyload, NULL, NULL); break;
        }
        if (err == HOOK_NO_ERR) {
            g_se_hooked[i] = 1;
            ok++;
        }
    }

    if (args && !strcmp(args, "enable=1"))
        __atomic_store_n(&g_enabled, 1, __ATOMIC_SEQ_CST);

    pr_info("selinux_hide: loaded (hooks=%d/%d, enabled=%d)\n", ok, NUM_SE_HOOKS, g_enabled);
    return 0;
}

static long sehide_ctl0(const char *args, char *__user out_msg, int outlen)
{
    char msg[128];
    int len;

    if (args) {
        if (!strcmp(args, "enable 1") || !strcmp(args, "1"))
            __atomic_store_n(&g_enabled, 1, __ATOMIC_SEQ_CST);
        else if (!strcmp(args, "enable 0") || !strcmp(args, "0"))
            __atomic_store_n(&g_enabled, 0, __ATOMIC_SEQ_CST);
    }

    len = snprintf(msg, sizeof(msg), "selinux_hide enabled=%d hooks=%u/%d blocked=%u",
                   __atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE),
                   count_active_hooks(), NUM_SE_HOOKS,
                   __atomic_load_n(&g_blocked_count, __ATOMIC_RELAXED));
    pr_info("selinux_hide: %s\n", msg);

    if (out_msg && outlen > 0 && len > 0) {
        int cp = len + 1;
        if (cp > outlen) cp = outlen;
        compat_copy_to_user(out_msg, msg, cp);
    }
    return 0;
}

static long sehide_exit(void *__user reserved)
{
    int i;

    __atomic_store_n(&g_enabled, 0, __ATOMIC_SEQ_CST);
    for (i = NUM_SE_HOOKS - 1; i >= 0; i--) {
        if (g_se_hooked[i] && g_se_addrs[i]) {
            unhook(g_se_addrs[i]);
            g_se_hooked[i] = 0;
        }
    }
    if (g_reboot_hooked && g_reboot_addr) {
        unhook(g_reboot_addr);
        g_reboot_hooked = 0;
    }
    pr_info("selinux_hide: unloaded cleanly\n");
    return 0;
}

KPM_INIT(sehide_init);
KPM_CTL0(sehide_ctl0);
KPM_EXIT(sehide_exit);
