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

#define SEHIDE_EACCES 13
#define SEHIDE_EFAULT 14
#define SEHIDE_EINVAL 22
#define SEHIDE_ENOSPC 28

#define MAX_CUSTOM_CTXS 32

typedef struct {
    volatile int locked;
} sehide_lock_t;

static inline void sehide_lock(sehide_lock_t *l)
{
    while (__atomic_test_and_set(&l->locked, __ATOMIC_ACQUIRE))
        __asm__ volatile("yield" ::: "memory");
}

static inline void sehide_unlock(sehide_lock_t *l)
{
    __atomic_clear(&l->locked, __ATOMIC_RELEASE);
}

static int g_enabled = 0;
static unsigned int g_blocked_count = 0;

static sehide_lock_t g_ctx_lock = { 0 };
static char g_custom_ctxs[MAX_CUSTOM_CTXS][SEHIDE_MAX_TOKEN_LEN];
static int g_custom_used[MAX_CUSTOM_CTXS] = { 0 };
static unsigned int g_custom_count = 0;

static void *g_reboot_addr = NULL;
static int g_reboot_hooked = 0;

#define NUM_SE_HOOKS 5
static void *g_se_addrs[NUM_SE_HOOKS] = { NULL };
static int g_se_hooked[NUM_SE_HOOKS] = { 0 };
static const char *g_se_syms[NUM_SE_HOOKS] = {
    "security_context_to_sid",          /* 0: 5 args (post-hook: constant-time vs invalid ctx) */
    "security_context_to_sid_force",    /* 1: 4 args (post-hook) */
    "security_context_to_sid_default",  /* 2: 6 args (post-hook) */
    "selinux_status_update_policyload", /* 3: 2 args */
    "security_read_policy",             /* 4: 3 args */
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

    if (__atomic_load_n(&g_custom_count, __ATOMIC_ACQUIRE) > 0) {
        int i, hit = 0;
        sehide_lock(&g_ctx_lock);
        for (i = 0; i < MAX_CUSTOM_CTXS; i++) {
            if (g_custom_used[i] && str_has(buf, g_custom_ctxs[i])) {
                hit = 1;
                break;
            }
        }
        sehide_unlock(&g_ctx_lock);
        if (hit)
            return 1;
    }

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

/*
 * Post-hook filtering on security_context_to_sid*:
 * Always lets the real policydb lookup execute so absent contexts (e.g. u:r:ksu:s0)
 * and random invalid contexts follow the exact same code path with zero A/B timing skew.
 * If the context actually resolved (ret == 0) and matches a root/framework label for a
 * target app, clear *sid and convert the return value to -EINVAL.
 */
static void post_filter_ctx_to_sid(uint64_t *ret_ptr, uint64_t ctx_addr, uint64_t ctx_len, uint64_t sid_addr)
{
    if ((int)(*ret_ptr) != 0)
        return;
    if (should_block_ctx((const char *)ctx_addr, (size_t)ctx_len)) {
        if (kptr_ok((void *)sid_addr))
            *(uint32_t *)sid_addr = 0U;
        *ret_ptr = (uint64_t)-SEHIDE_EINVAL;
    }
}

/* security_context_to_sid(state, scontext, scontext_len, sid, gfp) */
static void before_ctx_to_sid5(hook_fargs5_t *args, void *udata)
{
    args->local.data0 = args->arg1;
    args->local.data1 = args->arg2;
    args->local.data2 = args->arg3;
}

static void after_ctx_to_sid5(hook_fargs5_t *args, void *udata)
{
    post_filter_ctx_to_sid(&args->ret, args->local.data0, args->local.data1, args->local.data2);
}

/* security_context_to_sid_force(state, scontext, scontext_len, sid) */
static void before_ctx_to_sid4(hook_fargs4_t *args, void *udata)
{
    args->local.data0 = args->arg1;
    args->local.data1 = args->arg2;
    args->local.data2 = args->arg3;
}

static void after_ctx_to_sid4(hook_fargs4_t *args, void *udata)
{
    post_filter_ctx_to_sid(&args->ret, args->local.data0, args->local.data1, args->local.data2);
}

/* security_context_to_sid_default(state, scontext, scontext_len, sid, def_sid, gfp) */
static void before_ctx_to_sid6(hook_fargs6_t *args, void *udata)
{
    args->local.data0 = args->arg1;
    args->local.data1 = args->arg2;
    args->local.data2 = args->arg3;
}

static void after_ctx_to_sid6(hook_fargs6_t *args, void *udata)
{
    post_filter_ctx_to_sid(&args->ret, args->local.data0, args->local.data1, args->local.data2);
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

/* security_read_policy(state, data, len) */
static void before_read_policy(hook_fargs3_t *args, void *udata)
{
    if (!__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE))
        return;
    if (!is_target_app())
        return;
    __atomic_fetch_add(&g_blocked_count, 1U, __ATOMIC_RELAXED);
    args->skip_origin = 1;
    args->ret = (uint64_t)-SEHIDE_EACCES;
}

static int add_custom_ctx(const char *tok)
{
    int i, slot = -1;
    size_t k = 0;

    if (!tok || !tok[0])
        return -SEHIDE_EINVAL;

    sehide_lock(&g_ctx_lock);
    for (i = 0; i < MAX_CUSTOM_CTXS; i++) {
        if (g_custom_used[i] && strcmp(g_custom_ctxs[i], tok) == 0) {
            sehide_unlock(&g_ctx_lock);
            return 0;
        }
        if (!g_custom_used[i] && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        sehide_unlock(&g_ctx_lock);
        return -SEHIDE_ENOSPC;
    }
    while (tok[k] && k + 1 < SEHIDE_MAX_TOKEN_LEN) {
        g_custom_ctxs[slot][k] = tok[k];
        k++;
    }
    g_custom_ctxs[slot][k] = '\0';
    g_custom_used[slot] = 1;
    __atomic_fetch_add(&g_custom_count, 1U, __ATOMIC_RELEASE);
    sehide_unlock(&g_ctx_lock);
    return 0;
}

static void clear_custom_ctxs(void)
{
    int i;
    sehide_lock(&g_ctx_lock);
    for (i = 0; i < MAX_CUSTOM_CTXS; i++) {
        g_custom_used[i] = 0;
        g_custom_ctxs[i][0] = '\0';
    }
    __atomic_store_n(&g_custom_count, 0U, __ATOMIC_RELEASE);
    sehide_unlock(&g_ctx_lock);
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

    case CMD_SEHIDE_ADD_CONTEXT: {
        struct st_sehide_context c;
        memset(&c, 0, sizeof(c));
        if (g_copy_from_user && g_copy_from_user(&c, uarg, sizeof(c)) == 0) {
            c.token[SEHIDE_MAX_TOKEN_LEN - 1] = '\0';
            c.err = add_custom_ctx(c.token);
            c.custom_count = __atomic_load_n(&g_custom_count, __ATOMIC_RELAXED);
            compat_copy_to_user(uarg, &c, sizeof(c));
        } else {
            args->ret = (uint64_t)-SEHIDE_EFAULT;
        }
        break;
    }

    case CMD_SEHIDE_CLEAR_CONTEXTS: {
        struct st_sehide_context c;
        memset(&c, 0, sizeof(c));
        clear_custom_ctxs();
        c.custom_count = 0;
        c.err = 0;
        compat_copy_to_user(uarg, &c, sizeof(c));
        break;
    }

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
        case 0: err = hook_wrap5(g_se_addrs[i], before_ctx_to_sid5, after_ctx_to_sid5, NULL); break;
        case 1: err = hook_wrap4(g_se_addrs[i], before_ctx_to_sid4, after_ctx_to_sid4, NULL); break;
        case 2: err = hook_wrap6(g_se_addrs[i], before_ctx_to_sid6, after_ctx_to_sid6, NULL); break;
        case 3: err = hook_wrap2(g_se_addrs[i], before_status_policyload, NULL, NULL); break;
        case 4: err = hook_wrap3(g_se_addrs[i], before_read_policy, NULL, NULL); break;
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
    clear_custom_ctxs();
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
    clear_custom_ctxs();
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
