/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_avc_spoof.c - CMD_SUSFS_ENABLE_AVC_LOG_SPOOFING
 * Spoofs 'su'/'apatch'/'magisk' tcontext in SELinux AVC denial logs to 'kernel'.
 */
#include "susfs_core.h"

typedef int (*secid_to_secctx_fn_t)(uint32_t secid, char **secdata, uint32_t *seclen);
typedef void (*release_secctx_fn_t)(char *secdata, uint32_t seclen);

static void *g_avc_post_addr = NULL;
static int g_avc_post_hooked = 0;
static secid_to_secctx_fn_t g_secid_to_secctx = NULL;
static release_secctx_fn_t g_release_secctx = NULL;

static int g_avc_spoof_enabled = 0;
static uint32_t g_kernel_sid = 1U; /* SECSID_KERNEL = 1 in SELinux initial SIDs */

static int ctx_is_sus_domain(const char *ctx, uint32_t len)
{
    char buf[96];
    uint32_t n;

    if (!ctx || len == 0)
        return 0;
    n = len < (sizeof(buf) - 1) ? len : (uint32_t)(sizeof(buf) - 1);
    memcpy(buf, ctx, n);
    buf[n] = '\0';

    if (sus_str_contains(buf, ":su:") ||
        sus_str_contains(buf, ":magisk:") ||
        sus_str_contains(buf, ":magisk_file:") ||
        sus_str_contains(buf, ":apatch:") ||
        sus_str_contains(buf, ":ksu:") ||
        sus_str_contains(buf, ":ksu_file:") ||
        sus_str_contains(buf, ":xposed_data:") ||
        sus_str_contains(buf, ":xposed_file:") ||
        sus_str_contains(buf, ":lsposed_file:") ||
        sus_str_contains(buf, ":zygisk:") ||
        sus_str_contains(buf, ":zygisk_file:"))
        return 1;
    return 0;
}

static int sid_is_sus_domain(uint32_t sid)
{
    char *secdata = NULL;
    uint32_t seclen = 0;
    int is_sus = 0;

    if (sid == 0 || sid == g_kernel_sid)
        return 0;
    if (g_secid_to_secctx(sid, &secdata, &seclen) == 0 && secdata) {
        is_sus = ctx_is_sus_domain(secdata, seclen);
        g_release_secctx(secdata, seclen);
    }
    return is_sus;
}

static void before_avc_post_cb(hook_fargs2_t *args, void *udata)
{
    void *cad = (void *)args->arg1;
    void *sad;
    uint32_t ssid, tsid;
    uint32_t saved_ssid = 0, saved_tsid = 0;

    args->local.data0 = 0;
    args->local.data1 = 0;

    if (!__atomic_load_n(&g_avc_spoof_enabled, __ATOMIC_ACQUIRE))
        return;
    if (!g_secid_to_secctx || !g_release_secctx || !sus_kptr_valid(cad))
        return;

    sad = rd_ptr(cad, OFF_CAD_SELINUX_AUDIT_DATA);
    if (!sus_kptr_valid(sad))
        return;

    ssid = rd_u32(sad, OFF_SAD_SSID);
    tsid = rd_u32(sad, OFF_SAD_TSID);

    if (sid_is_sus_domain(ssid)) {
        saved_ssid = ssid;
        wr_u32(sad, OFF_SAD_SSID, g_kernel_sid);
    }
    if (sid_is_sus_domain(tsid)) {
        saved_tsid = tsid;
        wr_u32(sad, OFF_SAD_TSID, g_kernel_sid);
    }

    if (saved_ssid || saved_tsid) {
        args->local.data0 = (uint64_t)sad;
        args->local.data1 = (uint64_t)saved_ssid | ((uint64_t)saved_tsid << 32);
    }
}

static void after_avc_post_cb(hook_fargs2_t *args, void *udata)
{
    void *sad = (void *)args->local.data0;
    uint64_t packed = args->local.data1;
    uint32_t orig_ssid = (uint32_t)(packed & 0xffffffffULL);
    uint32_t orig_tsid = (uint32_t)(packed >> 32);

    if (!sad)
        return;
    if (orig_ssid)
        wr_u32(sad, OFF_SAD_SSID, orig_ssid);
    if (orig_tsid)
        wr_u32(sad, OFF_SAD_TSID, orig_tsid);
}

int feat_set_avc_spoof(int enabled)
{
    __atomic_store_n(&g_avc_spoof_enabled, enabled ? 1 : 0, __ATOMIC_SEQ_CST);
    SUS_LOGI("enable_avc_log_spoofing=%d\n", enabled ? 1 : 0);
    return 0;
}

int feat_get_avc_spoof(void)
{
    return __atomic_load_n(&g_avc_spoof_enabled, __ATOMIC_RELAXED);
}

int feat_avc_spoof_init(void)
{
    g_secid_to_secctx = (secid_to_secctx_fn_t)kallsyms_lookup_name("security_secid_to_secctx");
    g_release_secctx  = (release_secctx_fn_t)kallsyms_lookup_name("security_release_secctx");
    g_avc_post_addr   = (void *)kallsyms_lookup_name("avc_audit_post_callback");

    if (g_avc_post_addr && g_secid_to_secctx && g_release_secctx &&
        hook_wrap2(g_avc_post_addr, before_avc_post_cb, after_avc_post_cb, NULL) == HOOK_NO_ERR) {
        g_avc_post_hooked = 1;
        return 0;
    }
    return -1;
}

void feat_avc_spoof_exit(void)
{
    __atomic_store_n(&g_avc_spoof_enabled, 0, __ATOMIC_SEQ_CST);
    if (g_avc_post_hooked && g_avc_post_addr) {
        unhook(g_avc_post_addr);
        g_avc_post_hooked = 0;
    }
}
