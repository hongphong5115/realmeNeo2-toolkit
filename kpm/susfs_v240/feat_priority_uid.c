/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * feat_priority_uid.c - CMD_SUSFS_SET_PRIORITY_UID_FILTER
 * Hides selected app UIDs (10000..19999) from getpriority/setpriority/ioprio_get/ioprio_set.
 */
#include "susfs_core.h"

#define SUS_PRIO_USER       2
#define SUS_IOPRIO_WHO_USER 3

static void *g_prio_addrs[4] = { NULL, NULL, NULL, NULL };
static int g_prio_hooked[4] = { 0, 0, 0, 0 };
static const char *g_prio_syms[4] = {
    "__arm64_sys_getpriority",
    "__arm64_sys_setpriority",
    "__arm64_sys_ioprio_get",
    "__arm64_sys_ioprio_set",
};

static sus_lock_t g_prio_lock = { 0 };
static uint64_t g_prio_bitmap[SUSFS_UID_BITMAP_WORDS];
static int g_prio_count = 0;

static int should_hide_uid_query(int which, int target_who, int match_which)
{
    uid_t caller;
    uint32_t target_uid;

    if (__atomic_load_n(&g_prio_count, __ATOMIC_ACQUIRE) <= 0)
        return 0;
    if (which != match_which || target_who <= 0)
        return 0;

    caller = current_uid();
    target_uid = (uint32_t)target_who;
    if (caller == target_uid)
        return 0;
    if (!sus_is_target_app())
        return 0;

    return sus_uid_in_bitmap(g_prio_bitmap, target_uid);
}

static void before_sys_prio(hook_fargs1_t *args, void *udata)
{
    const uint64_t *regs = (const uint64_t *)args->arg0;

    if (!regs)
        return;
    if (should_hide_uid_query((int)regs[0], (int)regs[1], SUS_PRIO_USER)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ESRCH;
    }
}

static void before_sys_ioprio(hook_fargs1_t *args, void *udata)
{
    const uint64_t *regs = (const uint64_t *)args->arg0;

    if (!regs)
        return;
    if (should_hide_uid_query((int)regs[0], (int)regs[1], SUS_IOPRIO_WHO_USER)) {
        args->skip_origin = 1;
        args->ret = (uint64_t)-SUS_ESRCH;
    }
}

int feat_set_priority_uid_filter(const char *app_strings)
{
    int cnt = 0;

    sus_lock(&g_prio_lock);
    sus_parse_uid_csv(app_strings, g_prio_bitmap, &cnt);
    __atomic_store_n(&g_prio_count, cnt, __ATOMIC_RELEASE);
    sus_unlock(&g_prio_lock);

    SUS_LOGI("set_priority_uid_filter count=%d\n", cnt);
    return 0;
}

void feat_priority_uid_clear(void)
{
    size_t i;

    sus_lock(&g_prio_lock);
    for (i = 0; i < SUSFS_UID_BITMAP_WORDS; i++)
        g_prio_bitmap[i] = 0ULL;
    __atomic_store_n(&g_prio_count, 0, __ATOMIC_RELEASE);
    sus_unlock(&g_prio_lock);
}

int feat_priority_uid_count(void)
{
    return __atomic_load_n(&g_prio_count, __ATOMIC_RELAXED);
}

int feat_priority_uid_init(void)
{
    int i, ok = 0;

    for (i = 0; i < 4; i++) {
        g_prio_addrs[i] = (void *)kallsyms_lookup_name(g_prio_syms[i]);
        if (!g_prio_addrs[i])
            continue;
        if (hook_wrap1(g_prio_addrs[i],
                       (i < 2) ? before_sys_prio : before_sys_ioprio,
                       NULL, NULL) == HOOK_NO_ERR) {
            g_prio_hooked[i] = 1;
            ok++;
        }
    }
    return (ok == 4) ? 0 : -1;
}

void feat_priority_uid_exit(void)
{
    int i;

    __atomic_store_n(&g_prio_count, 0, __ATOMIC_SEQ_CST);
    for (i = 3; i >= 0; i--) {
        if (g_prio_hooked[i] && g_prio_addrs[i]) {
            unhook(g_prio_addrs[i]);
            g_prio_hooked[i] = 0;
        }
    }
}
