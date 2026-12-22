/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * rkpvb.kpm - Standalone APatch KPM for RKP green boot state via per-task
 *             ARM64 CPU hardware breakpoint on i2d_ASN1_OCTET_STRING.
 *
 * Targets stock RMX3370RU Linux 4.19.157-perf+ (bypasses CONFIG_MODULE_SIG_FORCE,
 * zero /proc/modules entries, zero kernel taint, zero kprobes).
 * Automatically syncs per-app picks from Najip/RKP-Mfr-Auto-Match WebUI files.
 */
#include "rkpvb_core.h"
#include "rkpvb_cbor.h"

KPM_NAME("rkpvb");
KPM_VERSION("1.0.1");
KPM_LICENSE("GPL v2");
KPM_AUTHOR("Najip");
KPM_DESCRIPTION("RKP green boot state via per-task hw breakpoint.");

/* Resolved kernel symbols */
reg_user_hwbp_fn_t       g_reg_hwbp          = NULL;
unreg_hwbp_fn_t          g_unreg_hwbp        = NULL;
task_work_add_fn_t       g_task_work_add     = NULL;
kmalloc_fn_t             g_kmalloc           = NULL;
kfree_fn_t               g_kfree             = NULL;
mutex_init_fn_t          g_mutex_init        = NULL;
mutex_lock_fn_t          g_mutex_lock        = NULL;
mutex_unlock_fn_t        g_mutex_unlock      = NULL;
rcu_lock_fn_t            g_rcu_read_lock     = NULL;
rcu_unlock_fn_t          g_rcu_read_unlock   = NULL;
sync_rcu_fn_t            g_sync_rcu          = NULL;
msleep_fn_t              g_msleep            = NULL;
put_task_fn_t            g_put_task_struct   = NULL;
get_task_mm_fn_t         g_get_task_mm       = NULL;
mmput_fn_t               g_mmput             = NULL;
down_read_fn_t           g_down_read         = NULL;
down_read_trylock_fn_t   g_down_read_trylock = NULL;
up_read_fn_t             g_up_read           = NULL;
access_process_vm_fn_t   g_access_process_vm = NULL;
arch_copy_from_user_fn_t g_copy_from_user    = NULL;
arch_copy_to_user_fn_t   g_copy_to_user      = NULL;
filp_open_fn_t           g_filp_open         = NULL;
filp_close_fn_t          g_filp_close        = NULL;
kernel_read_fn_t         g_kernel_read       = NULL;
task_pid_nr_ns_fn_t      g_task_pid_nr_ns    = NULL;
user_enable_ss_fn_t      g_user_enable_ss    = NULL;
void                    *g_init_task         = NULL;
void                    *g_init_pid_ns       = NULL;

/* Hook addresses */
static void *g_set_comm_addr = NULL;
static int   g_set_comm_hooked = 0;
static void *g_wake_new_addr = NULL;
static int   g_wake_new_hooked = 0;

/* Runtime state */
int g_rkpvb_debug = 0;
static int g_enabled = 1;
static int g_shutting_down = 0;
static int g_pending_tw = 0;
static unsigned int g_hit_count = 0;
static unsigned int g_patched_count = 0;
static unsigned int g_debug_hit_logs = 0;
static unsigned long g_last_bp_addr = 0;

/* Kernel sleepable mutexes (sizeof(struct mutex) = 40 -> 64-byte aligned buffer) */
static uint64_t g_armed_mutex[8];
static uint64_t g_webui_mutex[8];
static uint64_t g_mutex_key_a[2];
static uint64_t g_mutex_key_b[2];

/* Target packages: Duck (always) + WebUI vb_apps + manual ctl0 adds */
static rkp_lock_t g_cfg_lock = { 0 };
static char g_webui_pkgs[RKPVB_MAX_APPS][RKPVB_PKG_MAX];
static int  g_webui_count = 0;
static int  g_webui_off = 0;
static char g_manual_pkgs[RKPVB_MAX_APPS][RKPVB_PKG_MAX];
static int  g_manual_count = 0;

/* Cached file metadata for WebUI auto-sync */
static uint64_t g_vbfile_ino = 0;
static uint64_t g_vbfile_size = 0;
static uint64_t g_vbfile_m_sec = 0;
static uint64_t g_vbfile_m_nsec = 0;
static int      g_vbfile_existed = -1;

/* Separate tables so non-target apps can NEVER evict confirmed target processes! */
struct tracked_proc {
    int32_t       tgid;
    char          state;
    uint8_t       is_duck;
    uint64_t      born;
    uint64_t      last;
    unsigned long bp_va;
};

static rkp_lock_t g_tracked_lock = { 0 };
static struct tracked_proc g_targets[RKPVB_MAX_TRACKED];     /* ONLY 'Y' targets */
static struct tracked_proc g_nontargets[RKPVB_MAX_NONTARGET]; /* ONLY 'N' non-targets */
static uint64_t g_tracked_tick = 0;

/* Armed thread table (protected by g_armed_mutex, process context only) */
struct armed_slot {
    int   used;
    void *bp;
    void *task;
    unsigned long bp_addr;
};

static struct armed_slot g_armed[RKPVB_MAX_ARMED];
static int g_armed_count = 0;

/* ---- task refcount helpers (4.19 atomic_t usage at OFF_TASK_USAGE) ---- */
static inline int rkp_try_get_task(void *tsk)
{
    int *u = (int *)((uint8_t *)tsk + OFF_TASK_USAGE);
    int v = __atomic_load_n(u, __ATOMIC_RELAXED);
    while (v > 0) {
        if (__atomic_compare_exchange_n(u, &v, v + 1, 1, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
            return 1;
    }
    return 0;
}

static inline void rkp_get_task(void *tsk)
{
    int *u = (int *)((uint8_t *)tsk + OFF_TASK_USAGE);
    __atomic_fetch_add(u, 1, __ATOMIC_RELAXED);
}

static inline void rkp_put_task(void *tsk)
{
    int *u = (int *)((uint8_t *)tsk + OFF_TASK_USAGE);
    if (__atomic_sub_fetch(u, 1, __ATOMIC_ACQ_REL) == 0 && g_put_task_struct)
        g_put_task_struct(tsk);
}

static inline uint32_t rkp_task_uid(void *tsk)
{
    void *cred = rd_ptr(tsk, OFF_TASK_CRED);
    if (!rkp_kptr_valid(cred))
        cred = rd_ptr(tsk, OFF_TASK_REAL_CRED);
    if (!rkp_kptr_valid(cred))
        return 0;
    return rd_u32(cred, OFF_CRED_UID);
}

static inline uint64_t rkp_proc_born(void *tsk)
{
    void *leader = rd_ptr(tsk, OFF_TASK_GROUP_LEADER);
    if (rkp_kptr_valid(leader))
        return rd_u64(leader, OFF_TASK_START_TIME);
    return rd_u64(tsk, OFF_TASK_START_TIME);
}

static void rkp_str_copy(char *dst, const char *src, size_t max_len)
{
    size_t i = 0;
    if (!dst || max_len == 0)
        return;
    while (src && i + 1 < max_len && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void arm_task_with_va(void *task, unsigned long bp_va);

static void arm_all_threads_of_task(void *any_task, unsigned long va)
{
    void *leader;
    void **threads;
    int nt = 0, k;

    if (!rkp_kptr_valid(any_task) || !va || !g_rcu_read_lock || !g_rcu_read_unlock ||
        !g_kmalloc || !g_kfree)
        return;

    leader = rd_ptr(any_task, OFF_TASK_GROUP_LEADER);
    if (!rkp_kptr_valid(leader))
        leader = any_task;

    threads = (void **)g_kmalloc(256UL * sizeof(void *), RKPVB_GFP_KERNEL);
    if (!threads)
        return;

    g_rcu_read_lock();
    {
        void *head = (uint8_t *)leader + OFF_TASK_THREAD_GROUP;
        void *cur_node = head;
        int tg_guard = 0;
        do {
            void *t = (uint8_t *)cur_node - OFF_TASK_THREAD_GROUP;
            if (rkp_kptr_valid(t) && nt < 256 &&
                rd_u32(t, OFF_TASK_EXIT_STATE) == 0 &&
                !(rd_u32(t, OFF_TASK_FLAGS) & RKPVB_PF_EXITING) &&
                rkp_try_get_task(t)) {
                threads[nt++] = t;
            }
            cur_node = rd_ptr(t, OFF_TASK_THREAD_GROUP);
            tg_guard++;
        } while (rkp_kptr_valid(cur_node) && cur_node != head && tg_guard < 512);
    }
    g_rcu_read_unlock();

    for (k = 0; k < nt; k++) {
        arm_task_with_va(threads[k], va);
        rkp_put_task(threads[k]);
    }
    g_kfree(threads);
}

static int comm_matches_pkg_tail(const char *comm, const char *pkg)
{
    size_t clen, plen;
    if (!comm || !comm[0] || !pkg || !pkg[0])
        return 0;
    clen = strlen(comm);
    plen = strlen(pkg);
    if (plen <= 15)
        return strcmp(comm, pkg) == 0;
    /* Android setArgV0 sets comm to the last 15 chars of package name (e.g. "ne.duckdetector") */
    if (clen == 15 && memcmp(comm, pkg + plen - 15, 15) == 0)
        return 1;
    if (clen == 14 && memcmp(comm, pkg + plen - 14, 14) == 0)
        return 1;
    return 0;
}

static int comm_looks_like_target(const char *comm)
{
    uint64_t fl;
    int i, hit = 0;

    if (!comm || !comm[0])
        return 0;
    if (comm_matches_pkg_tail(comm, RKPVB_DUCK_PKG))
        return 1;

    fl = rkp_lock_irqsave(&g_cfg_lock);
    if (!__atomic_load_n(&g_webui_off, __ATOMIC_ACQUIRE)) {
        for (i = 0; i < g_webui_count; i++) {
            if (comm_matches_pkg_tail(comm, g_webui_pkgs[i])) {
                hit = 2;
                break;
            }
        }
    }
    if (!hit) {
        for (i = 0; i < g_manual_count; i++) {
            if (comm_matches_pkg_tail(comm, g_manual_pkgs[i])) {
                hit = 2;
                break;
            }
        }
    }
    rkp_unlock_irqrestore(&g_cfg_lock, fl);
    return hit;
}

/* ---- Tracked process tables (targets 'U'/'Y' NEVER evicted by non-targets 'N') ---- */
static char tracked_get(int32_t tgid, uint64_t born, uint8_t *out_is_duck)
{
    uint64_t fl = rkp_lock_irqsave(&g_tracked_lock);
    char st = 0;
    int i;
    for (i = 0; i < RKPVB_MAX_TRACKED; i++) {
        if ((g_targets[i].state == 'Y' || g_targets[i].state == 'U') &&
            g_targets[i].tgid == tgid && g_targets[i].born == born) {
            st = g_targets[i].state;
            if (out_is_duck)
                *out_is_duck = g_targets[i].is_duck;
            g_targets[i].last = ++g_tracked_tick;
            goto out;
        }
    }
    for (i = 0; i < RKPVB_MAX_NONTARGET; i++) {
        if (g_nontargets[i].state == 'N' && g_nontargets[i].tgid == tgid && g_nontargets[i].born == born) {
            st = 'N';
            g_nontargets[i].last = ++g_tracked_tick;
            goto out;
        }
    }
out:
    rkp_unlock_irqrestore(&g_tracked_lock, fl);
    return st;
}

static void tracked_set(int32_t tgid, uint64_t born, char state, uint8_t is_duck)
{
    uint64_t fl = rkp_lock_irqsave(&g_tracked_lock);
    int is_tgt = (state == 'Y' || state == 'U');
    struct tracked_proc *arr = is_tgt ? g_targets : g_nontargets;
    int max_n = is_tgt ? RKPVB_MAX_TRACKED : RKPVB_MAX_NONTARGET;
    int i, slot = -1, lru = 0;

    if (is_tgt) {
        for (i = 0; i < RKPVB_MAX_NONTARGET; i++) {
            if (g_nontargets[i].state && g_nontargets[i].tgid == tgid && g_nontargets[i].born == born)
                g_nontargets[i].state = 0;
        }
    }

    for (i = 0; i < max_n; i++) {
        if (arr[i].state && arr[i].tgid == tgid && arr[i].born == born) {
            if (state == 'Y' || arr[i].state != 'Y') {
                arr[i].state = state;
                arr[i].is_duck = is_duck;
            }
            arr[i].last = ++g_tracked_tick;
            goto out;
        }
        if (!arr[i].state) {
            if (slot < 0)
                slot = i;
        } else if (arr[i].last < arr[lru].last) {
            lru = i;
        }
    }
    if (slot < 0)
        slot = lru;
    arr[slot].tgid = tgid;
    arr[slot].born = born;
    arr[slot].state = state;
    arr[slot].is_duck = is_duck;
    arr[slot].bp_va = 0;
    arr[slot].last = ++g_tracked_tick;
out:
    rkp_unlock_irqrestore(&g_tracked_lock, fl);
}

static unsigned long tracked_get_va(int32_t tgid, uint64_t born)
{
    uint64_t fl = rkp_lock_irqsave(&g_tracked_lock);
    unsigned long va = 0;
    int i;
    for (i = 0; i < RKPVB_MAX_TRACKED; i++) {
        if ((g_targets[i].state == 'Y' || g_targets[i].state == 'U') &&
            g_targets[i].tgid == tgid && g_targets[i].born == born) {
            va = g_targets[i].bp_va;
            break;
        }
    }
    rkp_unlock_irqrestore(&g_tracked_lock, fl);
    return va;
}

static void tracked_set_va(int32_t tgid, uint64_t born, unsigned long va)
{
    uint64_t fl;
    int i;
    if (!va)
        return;
    fl = rkp_lock_irqsave(&g_tracked_lock);
    for (i = 0; i < RKPVB_MAX_TRACKED; i++) {
        if ((g_targets[i].state == 'Y' || g_targets[i].state == 'U') &&
            g_targets[i].tgid == tgid && g_targets[i].born == born) {
            g_targets[i].bp_va = va;
            break;
        }
    }
    rkp_unlock_irqrestore(&g_tracked_lock, fl);
}

static void tracked_clear_non_targets(void)
{
    uint64_t fl = rkp_lock_irqsave(&g_tracked_lock);
    int i;
    for (i = 0; i < RKPVB_MAX_NONTARGET; i++)
        g_nontargets[i].state = 0;
    rkp_unlock_irqrestore(&g_tracked_lock, fl);
}

/* ---- Auto-sync WebUI app list from Najip/RKP-Mfr-Auto-Match ---- */
static int file_exists_ro(const char *path)
{
    void *f;
    if (!g_filp_open || !g_filp_close)
        return 0;
    f = g_filp_open(path, RKPVB_O_RDONLY, 0);
    if (!rkp_kptr_valid(f))
        return 0;
    g_filp_close(f, NULL);
    return 1;
}

static int valid_pkg_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '.' || c == '_';
}

static void sync_webui_apps(int force)
{
    static const char *paths[2] = {
        "/data/adb/rkp_mfr_auto/state/vb_apps", /* v0.4.9+ */
        "/data/adb/rkp_mfr_auto.vb_apps",       /* v0.4.8 */
    };
    void *f = NULL, *inode;
    int off_flag, p, cnt = 0;
    uint64_t ino = 0, sz = 0, ms = 0, mn = 0;
    char *kbuf;
    long long pos = 0;
    long nread;
    uint64_t fl;

    if (!g_mutex_lock || !g_mutex_unlock || !g_filp_open || !g_filp_close || !g_kernel_read)
        return;

    g_mutex_lock(g_webui_mutex);

    off_flag = file_exists_ro("/data/adb/rkp_mfr_auto/state/vb_apps_off") ||
               file_exists_ro("/data/adb/rkp_mfr_auto.vb_apps_off");
    __atomic_store_n(&g_webui_off, off_flag, __ATOMIC_RELEASE);
    if (off_flag) {
        g_mutex_unlock(g_webui_mutex);
        return;
    }

    for (p = 0; p < 2; p++) {
        f = g_filp_open(paths[p], RKPVB_O_RDONLY, 0);
        if (rkp_kptr_valid(f))
            break;
        f = NULL;
    }

    if (!f) {
        if (force || g_vbfile_existed != 0) {
            fl = rkp_lock_irqsave(&g_cfg_lock);
            g_webui_count = 0;
            rkp_unlock_irqrestore(&g_cfg_lock, fl);
            g_vbfile_existed = 0;
            g_vbfile_ino = 0;
            g_vbfile_size = 0;
            g_vbfile_m_sec = 0;
            g_vbfile_m_nsec = 0;
        }
        g_mutex_unlock(g_webui_mutex);
        return;
    }

    inode = rd_ptr(f, OFF_FILE_F_INODE);
    if (rkp_kptr_valid(inode)) {
        ino = rd_u64(inode, OFF_INODE_I_INO);
        sz  = rd_u64(inode, OFF_INODE_I_SIZE);
        ms  = rd_u64(inode, OFF_INODE_I_MTIME_SEC);
        mn  = rd_u64(inode, OFF_INODE_I_MTIME_NSEC);
    }

    if (!force && g_vbfile_existed == 1 &&
        ino == g_vbfile_ino && sz == g_vbfile_size &&
        ms == g_vbfile_m_sec && mn == g_vbfile_m_nsec) {
        g_filp_close(f, NULL);
        g_mutex_unlock(g_webui_mutex);
        return;
    }

    kbuf = g_kmalloc ? (char *)g_kmalloc(4096, RKPVB_GFP_KERNEL) : NULL;
    if (!kbuf) {
        g_filp_close(f, NULL);
        g_mutex_unlock(g_webui_mutex);
        return;
    }

    nread = g_kernel_read(f, kbuf, 4095, &pos);
    g_filp_close(f, NULL);

    if (nread < 0)
        nread = 0;
    kbuf[nread] = '\0';

    {
        char tmp[RKPVB_MAX_APPS][RKPVB_PKG_MAX];
        long i = 0;
        while (i < nread && cnt < RKPVB_MAX_APPS) {
            char line[RKPVB_PKG_MAX];
            size_t l = 0;
            int has_dot = 0, bad = 0;
            while (i < nread && (kbuf[i] == '\r' || kbuf[i] == '\n' || kbuf[i] == ' ' || kbuf[i] == '\t'))
                i++;
            while (i < nread && kbuf[i] != '\n' && kbuf[i] != '\r') {
                char c = kbuf[i++];
                if (c == ' ' || c == '\t')
                    continue;
                if (!valid_pkg_char(c)) {
                    bad = 1;
                    continue;
                }
                if (c == '.')
                    has_dot = 1;
                if (l + 1 < sizeof(line))
                    line[l++] = c;
            }
            line[l] = '\0';
            if (!bad && has_dot && l >= 3 && strcmp(line, RKPVB_DUCK_PKG) != 0) {
                rkp_str_copy(tmp[cnt], line, RKPVB_PKG_MAX);
                cnt++;
            }
        }
        fl = rkp_lock_irqsave(&g_cfg_lock);
        for (i = 0; i < cnt; i++)
            rkp_str_copy(g_webui_pkgs[i], tmp[i], RKPVB_PKG_MAX);
        g_webui_count = cnt;
        rkp_unlock_irqrestore(&g_cfg_lock, fl);
    }

    g_kfree(kbuf);
    g_vbfile_existed = 1;
    g_vbfile_ino = ino;
    g_vbfile_size = sz;
    g_vbfile_m_sec = ms;
    g_vbfile_m_nsec = mn;
    tracked_clear_non_targets();
    RKPVB_DLOG("synced %d webui app(s)\n", cnt);
    g_mutex_unlock(g_webui_mutex);
}

/* Returns: 1 = Duck Detector (exact), 2 = WebUI/manual picked app, 0 = not target */
static int match_argv0(const char *argv0)
{
    size_t duck_len = sizeof(RKPVB_DUCK_PKG) - 1;
    uint64_t fl;
    int i, hit = 0;

    if (!argv0 || !argv0[0])
        return 0;

    /* Duck Detector: exact match ONLY (never :ksu_timing / :zygisk_fd_detector / app_zygote) */
    if (memcmp(argv0, RKPVB_DUCK_PKG, duck_len) == 0 && argv0[duck_len] == '\0')
        return 1;

    fl = rkp_lock_irqsave(&g_cfg_lock);
    if (!__atomic_load_n(&g_webui_off, __ATOMIC_ACQUIRE)) {
        for (i = 0; i < g_webui_count; i++) {
            size_t n = strlen(g_webui_pkgs[i]);
            if (n > 0 && memcmp(argv0, g_webui_pkgs[i], n) == 0 &&
                (argv0[n] == '\0' || argv0[n] == ':')) {
                hit = 2;
                break;
            }
        }
    }
    if (!hit) {
        for (i = 0; i < g_manual_count; i++) {
            size_t n = strlen(g_manual_pkgs[i]);
            if (n > 0 && memcmp(argv0, g_manual_pkgs[i], n) == 0 &&
                (argv0[n] == '\0' || argv0[n] == ':')) {
                hit = 2;
                break;
            }
        }
    }
    rkp_unlock_irqrestore(&g_cfg_lock, fl);
    return hit;
}

/* ---- Tagged-pointer-safe atomic user read/write ---- */
static inline int user_range_ok(unsigned long uaddr, size_t n)
{
    unsigned long untagged = uaddr & 0x00ffffffffffffffULL;
    if (!untagged || n == 0 || untagged + n < untagged)
        return 0;
    return (untagged + n) < 0x0000008000000000ULL;
}

static int peek_user(void *dst, unsigned long uaddr, size_t n)
{
    void *tsk = rkp_current();
    int *pfd;
    unsigned long left;

    if (!g_copy_from_user || !user_range_ok(uaddr, n))
        return -RKPVB_EFAULT;
    pfd = (int *)((uint8_t *)tsk + OFF_TASK_PAGEFAULT_DISABLED);
    (*pfd)++;
    __asm__ volatile("" ::: "memory");
    left = g_copy_from_user(dst, (const void __user *)uaddr, n);
    __asm__ volatile("" ::: "memory");
    (*pfd)--;
    return left ? -RKPVB_EFAULT : 0;
}

static int poke_user(unsigned long uaddr, const void *src, size_t n)
{
    void *tsk = rkp_current();
    int *pfd;
    unsigned long left;

    if (!g_copy_to_user || !user_range_ok(uaddr, n))
        return -RKPVB_EFAULT;
    pfd = (int *)((uint8_t *)tsk + OFF_TASK_PAGEFAULT_DISABLED);
    (*pfd)++;
    __asm__ volatile("" ::: "memory");
    left = g_copy_to_user((void __user *)uaddr, src, n);
    __asm__ volatile("" ::: "memory");
    (*pfd)--;
    return left ? -RKPVB_EFAULT : 0;
}

/* ---- ARM64 hardware breakpoint step-over (exact 4.19 hw_breakpoint.c mirror) ---- */
#define BCR_E        0x1ULL
#define BCR_PMC_MASK (0x3ULL << 1)
#define BCR_PMC_EL0  (RKPVB_AARCH64_BREAKPOINT_EL0 << 1)

#define BCR_R(n) case n: __asm__ volatile("mrs %0, dbgbcr" #n "_el1" : "=r"(v)); break
#define BCR_W(n) case n: __asm__ volatile("msr dbgbcr" #n "_el1, %0" :: "r"(v)); __asm__ volatile("isb"); break

static uint64_t bcr_read(int n)
{
    uint64_t v = 0;
    switch (n) {
    BCR_R(0);  BCR_R(1);  BCR_R(2);  BCR_R(3);
    BCR_R(4);  BCR_R(5);  BCR_R(6);  BCR_R(7);
    BCR_R(8);  BCR_R(9);  BCR_R(10); BCR_R(11);
    BCR_R(12); BCR_R(13); BCR_R(14); BCR_R(15);
    }
    return v;
}

static void bcr_write(int n, uint64_t v)
{
    switch (n) {
    BCR_W(0);  BCR_W(1);  BCR_W(2);  BCR_W(3);
    BCR_W(4);  BCR_W(5);  BCR_W(6);  BCR_W(7);
    BCR_W(8);  BCR_W(9);  BCR_W(10); BCR_W(11);
    BCR_W(12); BCR_W(13); BCR_W(14); BCR_W(15);
    }
}

static int brps_here(void)
{
    uint64_t dfr0;
    int n;
    __asm__ volatile("mrs %0, id_aa64dfr0_el1" : "=r"(dfr0));
    n = (int)((dfr0 >> 12) & 0xfULL) + 1;
    return n > RKPVB_ARM_MAX_BRP ? RKPVB_ARM_MAX_BRP : n;
}

static void rkpvb_step_over(void *regs)
{
    void *tsk = rkp_current();
    uint64_t pstate = rd_u64(regs, OFF_PT_REGS_PSTATE);
    uint32_t bps_dis = rd_u32(tsk, OFF_TASK_DBG_BPS_DISABLED);
    uint32_t wps_dis;
    uint64_t ti_flags;
    int i, n;

    if ((pstate & RKPVB_PSR_MODE_MASK) != RKPVB_PSR_MODE_EL0t || bps_dis)
        return;

    wr_u32(tsk, OFF_TASK_DBG_BPS_DISABLED, 1U);
    n = brps_here();
    for (i = 0; i < n; i++) {
        uint64_t ctrl = bcr_read(i);
        if ((ctrl & BCR_E) && (ctrl & BCR_PMC_MASK) == BCR_PMC_EL0)
            bcr_write(i, ctrl & ~BCR_E);
    }

    wps_dis = rd_u32(tsk, OFF_TASK_DBG_WPS_DISABLED);
    if (wps_dis)
        return;

    ti_flags = rd_u64(tsk, OFF_TASK_TI_FLAGS);
    if (ti_flags & (1ULL << RKPVB_TIF_SINGLESTEP)) {
        wr_u32(tsk, OFF_TASK_DBG_SUSPENDED_STEP, 1U);
    } else if (g_user_enable_ss) {
        g_user_enable_ss(tsk);
    } else {
        __atomic_fetch_or((uint64_t *)((uint8_t *)tsk + OFF_TASK_TI_FLAGS),
                          (1ULL << RKPVB_TIF_SINGLESTEP), __ATOMIC_SEQ_CST);
        wr_u64(regs, OFF_PT_REGS_PSTATE, pstate | RKPVB_DBG_SPSR_SS);
    }
}

/* ---- Breakpoint overflow callback (atomic context) ---- */
struct asn1_string_peek {
    int length;
    int type;
    unsigned long data;
};

#define PATCH_MAX 512

static int confirm_argv0_atomic(void *tsk)
{
    void *mm = rd_ptr(tsk, OFF_TASK_MM);
    unsigned long arg_s;
    char buf[RKPVB_PKG_MAX];

    if (!rkp_kptr_valid(mm))
        return 0;
    arg_s = (unsigned long)rd_u64(mm, OFF_MM_ARG_START);
    if (!arg_s)
        return 0;
    memset(buf, 0, sizeof(buf));
    if (peek_user(buf, arg_s, sizeof(buf) - 1) != 0)
        return 0;
    buf[sizeof(buf) - 1] = '\0';
    return match_argv0(buf);
}

static void rkpvb_patch_hit(void *regs)
{
    void *tsk = rkp_current();
    int32_t tgid = (int32_t)rd_u32(tsk, OFF_TASK_TGID);
    int32_t pid  = (int32_t)rd_u32(tsk, OFF_TASK_PID);
    uint64_t born = rkp_proc_born(tsk);
    struct asn1_string_peek st;
    unsigned long obj = (unsigned long)rd_u64(regs, OFF_PT_REGS_X0);
    unsigned char kbuf[PATCH_MAX];
    int newlen, did_edit = 0;
    char tstate;
    const char *why = "ok";

    __atomic_fetch_add(&g_hit_count, 1U, __ATOMIC_RELAXED);

    if (!__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE)) {
        why = "disabled";
        goto log_only;
    }
    tstate = tracked_get(tgid, born, NULL);
    if (tstate == 'U') {
        int m = confirm_argv0_atomic(tsk);
        if (m <= 0) {
            why = "unconfirmed_argv0";
            goto log_only;
        }
        tracked_set(tgid, born, 'Y', (uint8_t)(m == 1 ? 1 : 0));
        tstate = 'Y';
    }
    if (tstate != 'Y') {
        why = "untracked";
        goto log_only;
    }

    if (peek_user(&st, obj, sizeof(st)) != 0) {
        why = "peek_st_fail";
        goto log_only;
    }
    if (st.length <= 0 || st.length > (int)sizeof(kbuf) || !st.data) {
        why = "bad_len";
        goto log_only;
    }
    if (peek_user(kbuf, st.data, (size_t)st.length) != 0) {
        why = "peek_data_fail";
        goto log_only;
    }

    newlen = rkp_patch_vb(kbuf, st.length, &did_edit);
    if (!did_edit) {
        why = "no_edit";
        goto log_only;
    }

    if (poke_user(st.data, kbuf, (size_t)newlen) != 0) {
        why = "poke_data_fail";
        goto log_only;
    }
    if (newlen != st.length) {
        int nl = newlen;
        if (poke_user(obj, &nl, sizeof(nl)) != 0) {
            why = "poke_len_fail";
            goto log_only;
        }
    }

    __atomic_fetch_add(&g_patched_count, 1U, __ATOMIC_RELAXED);
    RKPVB_DLOG("PATCHED pid=%d tid=%d len=%d->%d head=%02x%02x%02x%02x\n",
               tgid, pid, st.length, newlen, kbuf[0], kbuf[1], kbuf[2], kbuf[3]);
    return;

log_only:
    if (__atomic_load_n(&g_rkpvb_debug, __ATOMIC_RELAXED) &&
        __atomic_fetch_add(&g_debug_hit_logs, 1U, __ATOMIC_RELAXED) < 40U) {
        pr_info(RKPVB_TAG "hit pid=%d tid=%d x0=%lx why=%s\n", tgid, pid, obj, why);
    }
}

static void rkpvb_bp_handler(void *bp, void *data, void *regs)
{
    rkpvb_patch_hit(regs);
    rkpvb_step_over(regs);
}

/* ---- Arming / reaping (process context: mutex OK) ---- */
static void arm_free_slot_locked(int idx)
{
    if (!g_armed[idx].used)
        return;
    g_armed[idx].used = 0;
    g_armed_count--;
    if (g_armed[idx].bp && g_unreg_hwbp)
        g_unreg_hwbp(g_armed[idx].bp);
    if (g_armed[idx].task)
        rkp_put_task(g_armed[idx].task);
    g_armed[idx].bp = NULL;
    g_armed[idx].task = NULL;
    g_armed[idx].bp_addr = 0;
}

static void reap_dead_locked(void)
{
    int i;
    for (i = 0; i < RKPVB_MAX_ARMED; i++) {
        if (!g_armed[i].used || !g_armed[i].task)
            continue;
        if (rd_u32(g_armed[i].task, OFF_TASK_EXIT_STATE) != 0 ||
            (rd_u32(g_armed[i].task, OFF_TASK_FLAGS) & RKPVB_PF_EXITING)) {
            arm_free_slot_locked(i);
        }
    }
}

static int task_is_armed_locked(void *task)
{
    int i;
    for (i = 0; i < RKPVB_MAX_ARMED; i++) {
        if (g_armed[i].used && g_armed[i].task == task)
            return 1;
    }
    return 0;
}

static void arm_task_with_va(void *task, unsigned long bp_va)
{
    uint8_t attr[SZ_PERF_EVENT_ATTR];
    void *bp;
    int i, slot = -1;

    if (__atomic_load_n(&g_shutting_down, __ATOMIC_ACQUIRE) || !bp_va || !g_reg_hwbp)
        return;

    g_mutex_lock(g_armed_mutex);
    reap_dead_locked();
    if (task_is_armed_locked(task)) {
        g_mutex_unlock(g_armed_mutex);
        return;
    }
    g_mutex_unlock(g_armed_mutex);

    memset(attr, 0, sizeof(attr));
    wr_u32(attr, OFF_PEA_TYPE, RKPVB_PERF_TYPE_BREAKPOINT);
    wr_u32(attr, OFF_PEA_SIZE, (uint32_t)SZ_PERF_EVENT_ATTR);
    wr_u64(attr, OFF_PEA_SAMPLE_PERIOD, 1ULL);
    wr_u64(attr, OFF_PEA_FLAGS, RKPVB_PEA_FLAG_PINNED);
    wr_u32(attr, OFF_PEA_BP_TYPE, RKPVB_HW_BREAKPOINT_X);
    wr_u64(attr, OFF_PEA_BP_ADDR, (uint64_t)bp_va);
    wr_u64(attr, OFF_PEA_BP_LEN, RKPVB_HW_BREAKPOINT_LEN_4);

    bp = g_reg_hwbp(attr, rkpvb_bp_handler, NULL, task);
    if (!rkp_kptr_valid(bp)) {
        RKPVB_DLOG("register_user_hw_breakpoint tid=%d failed\n", (int)rd_u32(task, OFF_TASK_PID));
        return;
    }

    rkp_get_task(task);

    g_mutex_lock(g_armed_mutex);
    reap_dead_locked();
    if (!__atomic_load_n(&g_shutting_down, __ATOMIC_ACQUIRE) && !task_is_armed_locked(task)) {
        for (i = 0; i < RKPVB_MAX_ARMED; i++) {
            if (!g_armed[i].used) {
                slot = i;
                break;
            }
        }
    }
    if (slot >= 0) {
        g_armed[slot].used = 1;
        g_armed[slot].bp = bp;
        g_armed[slot].task = task;
        g_armed[slot].bp_addr = bp_va;
        g_armed_count++;
        __atomic_store_n(&g_last_bp_addr, bp_va, __ATOMIC_RELEASE);
        g_mutex_unlock(g_armed_mutex);
        RKPVB_DLOG("armed tid=%d bp=%lx\n", (int)rd_u32(task, OFF_TASK_PID), bp_va);
        return;
    }
    g_mutex_unlock(g_armed_mutex);

    g_unreg_hwbp(bp);
    rkp_put_task(task);
}

static int read_task_argv0(void *task, void *mm, char *out, size_t max_len)
{
    unsigned long arg_s, arg_e, len;

    if (!rkp_kptr_valid(task) || !rkp_kptr_valid(mm) || !g_access_process_vm || max_len < 2)
        return 0;
    arg_s = (unsigned long)rd_u64(mm, OFF_MM_ARG_START);
    arg_e = (unsigned long)rd_u64(mm, OFF_MM_ARG_END);
    if (!arg_s || arg_e <= arg_s)
        return 0;
    len = arg_e - arg_s;
    if (len >= max_len)
        len = max_len - 1;
    if (g_access_process_vm(task, arg_s, out, (int)len, 0) <= 0)
        return 0;
    out[len] = '\0';
    return out[0] != '\0';
}

static void inspect_and_arm_current(void)
{
    void *tsk = rkp_current();
    void *mm;
    int32_t tgid = (int32_t)rd_u32(tsk, OFF_TASK_TGID);
    uint64_t born = rkp_proc_born(tsk);
    char st;
    char argv0[RKPVB_PKG_MAX];
    unsigned long va;
    int newly_armed_proc = 0;

    if (rd_u32(tsk, OFF_TASK_FLAGS) & RKPVB_PF_EXITING)
        return;
    if (!g_get_task_mm || !g_mmput)
        return;

    st = tracked_get(tgid, born, NULL);
    if (st == 'N')
        return;

    /* Fast path: already-confirmed target with cached per-process VA -> zero mmap_sem! */
    if (st == 'Y') {
        va = tracked_get_va(tgid, born);
        if (va) {
            arm_task_with_va(tsk, va);
            return;
        }
    }

    mm = g_get_task_mm(tsk);
    if (!rkp_kptr_valid(mm))
        return;

    if (st != 'Y') {
        int m = 0;
        if (read_task_argv0(tsk, mm, argv0, sizeof(argv0))) {
            /* Android 13 USAP/Zygote sets comm right BEFORE overwriting argv[0]! */
            int is_preinit = (strcmp(argv0, "usap64") == 0 || strcmp(argv0, "usap32") == 0 ||
                              strcmp(argv0, "zygote64") == 0 || strcmp(argv0, "zygote") == 0 ||
                              strcmp(argv0, "main") == 0 || strcmp(argv0, "<pre-initialized>") == 0);
            if (!is_preinit) {
                m = match_argv0(argv0);
                if (m > 0) {
                    tracked_set(tgid, born, 'Y', (uint8_t)(m == 1 ? 1 : 0));
                    newly_armed_proc = 1;
                    RKPVB_DLOG("confirmed target pid=%d (%s)\n", tgid, argv0);
                } else if (st == 0) {
                    tracked_set(tgid, born, 'N', 0);
                    g_mmput(mm);
                    return;
                }
            } else if (st != 'U') {
                g_mmput(mm);
                return;
            } else {
                newly_armed_proc = 1;
            }
        } else if (st != 'U') {
            g_mmput(mm);
            return;
        }
    }

    va = tracked_get_va(tgid, born);
    if (!va) {
        va = rkpvb_resolve_bp_addr(tsk, mm);
        if (va)
            tracked_set_va(tgid, born, va);
    }
    g_mmput(mm);
    if (va) {
        if (newly_armed_proc)
            arm_all_threads_of_task(tsk, va);
        else
            arm_task_with_va(tsk, va);
    }
}

static void arm_tw_cb(struct rkp_callback_head *head)
{
    if (!__atomic_load_n(&g_shutting_down, __ATOMIC_ACQUIRE))
        inspect_and_arm_current();
    if (g_kfree)
        g_kfree(head);
    __atomic_fetch_sub(&g_pending_tw, 1, __ATOMIC_ACQ_REL);
}

static void queue_arm_tw(void *task)
{
    struct rkp_callback_head *tw;

    if (__atomic_load_n(&g_shutting_down, __ATOMIC_ACQUIRE) ||
        !g_kmalloc || !g_kfree || !g_task_work_add)
        return;

    tw = (struct rkp_callback_head *)g_kmalloc(sizeof(*tw), RKPVB_GFP_ATOMIC);
    if (!tw)
        return;
    tw->next = NULL;
    tw->func = arm_tw_cb;

    __atomic_fetch_add(&g_pending_tw, 1, __ATOMIC_ACQ_REL);
    if (g_task_work_add(task, tw, 1) != 0) {
        g_kfree(tw);
        __atomic_fetch_sub(&g_pending_tw, 1, __ATOMIC_ACQ_REL);
    }
}

/* ---- KernelPatch hook_wrap callbacks (zero kprobes!) ---- */
static void after_set_task_comm(hook_fargs3_t *args, void *udata)
{
    void *tsk = (void *)args->arg0;
    const char *buf = (const char *)args->arg1;
    uint32_t uid, app_id;
    int32_t tgid;
    uint64_t born;
    char st;
    int cm;

    if (__atomic_load_n(&g_shutting_down, __ATOMIC_ACQUIRE))
        return;
    if (!rkp_kptr_valid(tsk) || tsk != rkp_current())
        return;
    uid = rkp_task_uid(tsk);
    app_id = uid % RKPVB_AID_USER_OFF;
    if (app_id < RKPVB_AID_APP_START || app_id > RKPVB_AID_APP_END)
        return;

    tgid = (int32_t)rd_u32(tsk, OFF_TASK_TGID);
    born = rkp_proc_born(tsk);
    st = tracked_get(tgid, born, NULL);

    /*
     * STRICT ZERO-TOUCH ISOLATION:
     * Only queue task_work when comm matches a target package tail (e.g.
     * "ne.duckdetector") or the process is already tracked as 'U'/'Y'.
     * Never inject task_work, filp_open, or access_process_vm into GMS,
     * Play Store, or any non-target app!
     */
    cm = rkp_kptr_valid(buf) ? comm_looks_like_target(buf) : 0;
    if (cm > 0) {
        if (st != 'Y')
            tracked_set(tgid, born, 'U', (uint8_t)(cm == 1 ? 1 : 0));
        queue_arm_tw(tsk);
        return;
    }

    if (st == 'Y' || st == 'U')
        queue_arm_tw(tsk);
}

static void after_wake_up_new_task(hook_fargs1_t *args, void *udata)
{
    void *p = (void *)args->arg0;
    int32_t tgid;
    uint64_t born;
    char st;

    if (__atomic_load_n(&g_shutting_down, __ATOMIC_ACQUIRE))
        return;
    if (!rkp_kptr_valid(p))
        return;
    tgid = (int32_t)rd_u32(p, OFF_TASK_TGID);
    born = rkp_proc_born(p);
    st = tracked_get(tgid, born, NULL);
    if (st != 'Y' && st != 'U')
        return;
    queue_arm_tw(p);
}

/* ---- Scan live processes (hot-load / ctl0 sync) ---- */
#define SCAN_MAX_TASKS 128

static void scan_running_targets(void)
{
    void **snap;
    int n = 0, i;
    void *g;

    if (!g_init_task || !g_rcu_read_lock || !g_rcu_read_unlock ||
        !g_kmalloc || !g_kfree || !g_get_task_mm || !g_mmput)
        return;

    sync_webui_apps(1);

    snap = (void **)g_kmalloc((size_t)SCAN_MAX_TASKS * sizeof(void *), RKPVB_GFP_KERNEL);
    if (!snap)
        return;

    /* Snapshot live app group leaders under RCU, then inspect argv[0] outside RCU */
    g_rcu_read_lock();
    {
        void *next_list = rd_ptr(g_init_task, OFF_TASK_TASKS);
        int guard = 0;
        while (rkp_kptr_valid(next_list) && guard < 4096) {
            g = (uint8_t *)next_list - OFF_TASK_TASKS;
            if (g == g_init_task)
                break;
            {
                uint32_t app_id = rkp_task_uid(g) % RKPVB_AID_USER_OFF;
                if (app_id >= RKPVB_AID_APP_START && app_id <= RKPVB_AID_APP_END &&
                    n < SCAN_MAX_TASKS &&
                    rd_u32(g, OFF_TASK_EXIT_STATE) == 0 &&
                    !(rd_u32(g, OFF_TASK_FLAGS) & RKPVB_PF_EXITING) &&
                    rkp_try_get_task(g)) {
                    snap[n++] = g;
                }
            }
            next_list = rd_ptr(g, OFF_TASK_TASKS);
            guard++;
        }
    }
    g_rcu_read_unlock();

    for (i = 0; i < n; i++) {
        void *leader = snap[i];
        void *mm = g_get_task_mm(leader);
        char argv0[RKPVB_PKG_MAX];
        if (rkp_kptr_valid(mm)) {
            if (read_task_argv0(leader, mm, argv0, sizeof(argv0))) {
                int m = match_argv0(argv0);
                if (m > 0) {
                    int32_t tgid = (int32_t)rd_u32(leader, OFF_TASK_TGID);
                    uint64_t born = rkp_proc_born(leader);
                    unsigned long va = rkpvb_resolve_bp_addr(leader, mm);
                    tracked_set(tgid, born, 'Y', (uint8_t)(m == 1 ? 1 : 0));
                    if (va) {
                        tracked_set_va(tgid, born, va);
                        arm_all_threads_of_task(leader, va);
                    }
                }
            }
            g_mmput(mm);
        }
        rkp_put_task(leader);
    }

    g_kfree(snap);
}

/* ---- Startup self-verification guard (zero-panic guarantee) ---- */
static int layout_ok(void)
{
    void *tsk = rkp_current();
    void *mm, *active_mm, *leader;
    int32_t pid, tgid, vpid, vtgid;
    uint32_t bps, wps, sstep, pfd;

    if (!rkp_kptr_valid(tsk))
        return 0;

    mm        = rd_ptr(tsk, OFF_TASK_MM);
    active_mm = rd_ptr(tsk, OFF_TASK_ACTIVE_MM);
    leader    = rd_ptr(tsk, OFF_TASK_GROUP_LEADER);
    pid       = (int32_t)rd_u32(tsk, OFF_TASK_PID);
    tgid      = (int32_t)rd_u32(tsk, OFF_TASK_TGID);
    sstep     = rd_u32(tsk, OFF_TASK_DBG_SUSPENDED_STEP);
    bps       = rd_u32(tsk, OFF_TASK_DBG_BPS_DISABLED);
    wps       = rd_u32(tsk, OFF_TASK_DBG_WPS_DISABLED);
    pfd       = rd_u32(tsk, OFF_TASK_PAGEFAULT_DISABLED);

    if (!rkp_kptr_valid(leader) || (int32_t)rd_u32(leader, OFF_TASK_TGID) != tgid)
        return 0;
    if (mm && mm != active_mm)
        return 0;
    if (sstep > 1U || bps > 1U || wps > 1U || pfd > 4U)
        return 0;

    if (g_task_pid_nr_ns && g_init_pid_ns) {
        vpid  = g_task_pid_nr_ns(tsk, RKPVB_PIDTYPE_PID, g_init_pid_ns);
        vtgid = g_task_pid_nr_ns(tsk, RKPVB_PIDTYPE_TGID, g_init_pid_ns);
        if (vpid != pid || vtgid != tgid)
            return 0;
    }

    return 1;
}

/* ---- KPM lifecycle ---- */
static long rkpvb_init(const char *args, const char *event, void *__user reserved)
{
    g_reg_hwbp          = (reg_user_hwbp_fn_t)kallsyms_lookup_name("register_user_hw_breakpoint");
    g_unreg_hwbp        = (unreg_hwbp_fn_t)kallsyms_lookup_name("unregister_hw_breakpoint");
    g_task_work_add     = (task_work_add_fn_t)kallsyms_lookup_name("task_work_add");
    g_kmalloc           = (kmalloc_fn_t)kallsyms_lookup_name("__kmalloc");
    g_kfree             = (kfree_fn_t)kallsyms_lookup_name("kfree");
    g_mutex_init        = (mutex_init_fn_t)kallsyms_lookup_name("__mutex_init");
    g_mutex_lock        = (mutex_lock_fn_t)kallsyms_lookup_name("mutex_lock");
    g_mutex_unlock      = (mutex_unlock_fn_t)kallsyms_lookup_name("mutex_unlock");
    g_rcu_read_lock     = (rcu_lock_fn_t)kallsyms_lookup_name("__rcu_read_lock");
    g_rcu_read_unlock   = (rcu_unlock_fn_t)kallsyms_lookup_name("__rcu_read_unlock");
    g_sync_rcu          = (sync_rcu_fn_t)kallsyms_lookup_name("synchronize_rcu");
    g_msleep            = (msleep_fn_t)kallsyms_lookup_name("msleep");
    g_put_task_struct   = (put_task_fn_t)kallsyms_lookup_name("__put_task_struct");
    g_get_task_mm       = (get_task_mm_fn_t)kallsyms_lookup_name("get_task_mm");
    g_mmput             = (mmput_fn_t)kallsyms_lookup_name("mmput");
    g_down_read         = (down_read_fn_t)kallsyms_lookup_name("down_read");
    g_down_read_trylock = (down_read_trylock_fn_t)kallsyms_lookup_name("down_read_trylock");
    g_up_read           = (up_read_fn_t)kallsyms_lookup_name("up_read");
    g_access_process_vm = (access_process_vm_fn_t)kallsyms_lookup_name("access_process_vm");
    g_copy_from_user    = (arch_copy_from_user_fn_t)kallsyms_lookup_name("__arch_copy_from_user");
    g_copy_to_user      = (arch_copy_to_user_fn_t)kallsyms_lookup_name("__arch_copy_to_user");
    g_filp_open         = (filp_open_fn_t)kallsyms_lookup_name("filp_open");
    g_filp_close        = (filp_close_fn_t)kallsyms_lookup_name("filp_close");
    g_kernel_read       = (kernel_read_fn_t)kallsyms_lookup_name("kernel_read");
    g_task_pid_nr_ns    = (task_pid_nr_ns_fn_t)kallsyms_lookup_name("__task_pid_nr_ns");
    g_user_enable_ss    = (user_enable_ss_fn_t)kallsyms_lookup_name("user_enable_single_step");
    g_init_task         = (void *)kallsyms_lookup_name("init_task");
    g_init_pid_ns       = (void *)kallsyms_lookup_name("init_pid_ns");

    if (!g_reg_hwbp || !g_unreg_hwbp || !g_task_work_add || !g_kmalloc || !g_kfree ||
        !g_mutex_init || !g_mutex_lock || !g_mutex_unlock || !g_access_process_vm ||
        !g_copy_from_user || !g_copy_to_user || !g_get_task_mm || !g_mmput ||
        !g_down_read_trylock || !g_up_read) {
        pr_err(RKPVB_TAG "missing required kernel symbols\n");
        return -RKPVB_EINVAL;
    }

    if (!layout_ok()) {
        pr_err(RKPVB_TAG "task_struct layout mismatch - refusing to load\n");
        return -RKPVB_EINVAL;
    }

    if (args && strcmp(args, "debug=1") == 0)
        __atomic_store_n(&g_rkpvb_debug, 1, __ATOMIC_SEQ_CST);

    g_mutex_init(g_armed_mutex, "rkpvb_armed", g_mutex_key_a);
    g_mutex_init(g_webui_mutex, "rkpvb_webui", g_mutex_key_b);

    g_set_comm_addr = (void *)kallsyms_lookup_name("__set_task_comm");
    g_wake_new_addr = (void *)kallsyms_lookup_name("wake_up_new_task");
    if (!g_set_comm_addr || !g_wake_new_addr) {
        pr_err(RKPVB_TAG "__set_task_comm or wake_up_new_task not found\n");
        return -RKPVB_EINVAL;
    }

    if (hook_wrap3(g_set_comm_addr, NULL, after_set_task_comm, NULL) != HOOK_NO_ERR) {
        pr_err(RKPVB_TAG "failed to hook __set_task_comm\n");
        return -RKPVB_EINVAL;
    }
    g_set_comm_hooked = 1;

    if (hook_wrap1(g_wake_new_addr, NULL, after_wake_up_new_task, NULL) != HOOK_NO_ERR) {
        unhook(g_set_comm_addr);
        g_set_comm_hooked = 0;
        pr_err(RKPVB_TAG "failed to hook wake_up_new_task\n");
        return -RKPVB_EINVAL;
    }
    g_wake_new_hooked = 1;

    /* Sync WebUI picks in root context (never from untrusted/GMS app task_work!) */
    if (!event || strcmp(event, "load-file") == 0)
        scan_running_targets();
    else if (strcmp(event, "post-fs-data") == 0)
        sync_webui_apps(1);

    RKPVB_DLOG("loaded cleanly (bp=%lx armed=%d)\n",
               __atomic_load_n(&g_last_bp_addr, __ATOMIC_RELAXED), g_armed_count);
    return 0;
}

static long rkpvb_ctl0(const char *args, char *__user out_msg, int outlen)
{
    char msg[240];
    int len;

    if (args && args[0]) {
        if (strcmp(args, "enable 1") == 0 || strcmp(args, "1") == 0) {
            __atomic_store_n(&g_enabled, 1, __ATOMIC_SEQ_CST);
        } else if (strcmp(args, "enable 0") == 0 || strcmp(args, "0") == 0) {
            __atomic_store_n(&g_enabled, 0, __ATOMIC_SEQ_CST);
        } else if (strcmp(args, "debug 1") == 0) {
            __atomic_store_n(&g_debug_hit_logs, 0U, __ATOMIC_RELAXED);
            __atomic_store_n(&g_rkpvb_debug, 1, __ATOMIC_SEQ_CST);
        } else if (strcmp(args, "debug 0") == 0) {
            __atomic_store_n(&g_rkpvb_debug, 0, __ATOMIC_SEQ_CST);
        } else if (strcmp(args, "sync") == 0 || strcmp(args, "scan") == 0) {
            scan_running_targets();
        } else if (strncmp(args, "add ", 4) == 0 && args[4]) {
            const char *pkg = args + 4;
            uint64_t fl = rkp_lock_irqsave(&g_cfg_lock);
            int i, dup = 0;
            for (i = 0; i < g_manual_count; i++) {
                if (strcmp(g_manual_pkgs[i], pkg) == 0) { dup = 1; break; }
            }
            if (!dup && g_manual_count < RKPVB_MAX_APPS) {
                rkp_str_copy(g_manual_pkgs[g_manual_count], pkg, RKPVB_PKG_MAX);
                g_manual_count++;
            }
            rkp_unlock_irqrestore(&g_cfg_lock, fl);
            tracked_clear_non_targets();
            scan_running_targets();
        } else if (strcmp(args, "clear") == 0) {
            uint64_t fl = rkp_lock_irqsave(&g_cfg_lock);
            g_manual_count = 0;
            rkp_unlock_irqrestore(&g_cfg_lock, fl);
        }
    }

    len = snprintf(msg, sizeof(msg),
                   "rkpvb enabled=%d bp=0x%lx hits=%u patched=%u armed=%d webui=%d manual=%d debug=%d",
                   __atomic_load_n(&g_enabled, __ATOMIC_RELAXED),
                   __atomic_load_n(&g_last_bp_addr, __ATOMIC_RELAXED),
                   __atomic_load_n(&g_hit_count, __ATOMIC_RELAXED),
                   __atomic_load_n(&g_patched_count, __ATOMIC_RELAXED),
                   g_armed_count,
                   g_webui_count,
                   g_manual_count,
                   __atomic_load_n(&g_rkpvb_debug, __ATOMIC_RELAXED));

    RKPVB_DLOG("%s\n", msg);

    if (out_msg && outlen > 0 && len > 0) {
        int cp = len + 1;
        if (cp > outlen)
            cp = outlen;
        compat_copy_to_user(out_msg, msg, cp);
    }
    return 0;
}

static long rkpvb_exit(void *__user reserved)
{
    int i;

    __atomic_store_n(&g_shutting_down, 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&g_enabled, 0, __ATOMIC_SEQ_CST);

    if (g_wake_new_hooked && g_wake_new_addr) {
        unhook(g_wake_new_addr);
        g_wake_new_hooked = 0;
    }
    if (g_set_comm_hooked && g_set_comm_addr) {
        unhook(g_set_comm_addr);
        g_set_comm_hooked = 0;
    }

    for (i = 0; __atomic_load_n(&g_pending_tw, __ATOMIC_ACQUIRE) > 0 && i < 300; i++) {
        if (g_msleep)
            g_msleep(10);
    }
    if (g_sync_rcu)
        g_sync_rcu();
    if (g_msleep)
        g_msleep(20);

    g_mutex_lock(g_armed_mutex);
    for (i = 0; i < RKPVB_MAX_ARMED; i++)
        arm_free_slot_locked(i);
    g_mutex_unlock(g_armed_mutex);

    rkpvb_elf_reset_cache();
    RKPVB_DLOG("unloaded cleanly\n");
    return 0;
}

KPM_INIT(rkpvb_init);
KPM_CTL0(rkpvb_ctl0);
KPM_EXIT(rkpvb_exit);
