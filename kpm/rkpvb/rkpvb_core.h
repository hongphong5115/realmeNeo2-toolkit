/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _RKPVB_CORE_H_
#define _RKPVB_CORE_H_

#include <common.h>
#include <compiler.h>
#include <hook.h>
#include <kallsyms.h>
#include <kpmodule.h>
#include <kputils.h>
#include <linux/kernel.h>
#include <linux/printk.h>
#include <linux/string.h>

#include "rkpvb_offsets_419.h"

#define RKPVB_TAG            "rkpvb: "
#define RKPVB_DUCK_PKG       "com.eltavine.duckdetector"
#define RKPVB_MAX_APPS       32
#define RKPVB_PKG_MAX        128
#define RKPVB_MAX_TRACKED    32
#define RKPVB_MAX_NONTARGET  64
#define RKPVB_MAX_ARMED      1024
#define RKPVB_AID_USER_OFF   100000U
#define RKPVB_AID_APP_START  10000U
#define RKPVB_AID_APP_END    19999U

#define RKPVB_EINVAL         22
#define RKPVB_EFAULT         14
#define RKPVB_GFP_KERNEL     0x6000c0U /* 4.19: __GFP_RECLAIM|__GFP_IO|__GFP_FS */
#define RKPVB_GFP_ATOMIC     0x480020U /* 4.19: __GFP_HIGH|__GFP_ATOMIC|__GFP_KSWAPD_RECLAIM */
#define RKPVB_O_RDONLY       0
#define RKPVB_PIDTYPE_PID    0
#define RKPVB_PIDTYPE_TGID   1

static inline int rkp_kptr_valid(const void *p)
{
    uintptr_t a = (uintptr_t)p;
    return a >= 0xffffff8000000000ULL && a < 0xfffffffffffff000ULL;
}

static inline void *rkp_current(void)
{
    void *tsk;
    __asm__ volatile("mrs %0, sp_el0" : "=r"(tsk));
    return tsk;
}

/* Lightweight IRQ-safe spinlock for atomic breakpoint handler & hooks */
typedef struct {
    volatile int locked;
} rkp_lock_t;

static inline uint64_t rkp_lock_irqsave(rkp_lock_t *l)
{
    uint64_t flags;
    __asm__ volatile("mrs %0, daif\n\tmsr daifset, #2" : "=r"(flags) :: "memory");
    while (__atomic_test_and_set(&l->locked, __ATOMIC_ACQUIRE))
        __asm__ volatile("yield" ::: "memory");
    return flags;
}

static inline void rkp_unlock_irqrestore(rkp_lock_t *l, uint64_t flags)
{
    __atomic_clear(&l->locked, __ATOMIC_RELEASE);
    __asm__ volatile("msr daif, %0" :: "r"(flags) : "memory");
}

/* Safe byte-level struct accessors */
static inline uint64_t rd_u64(const void *base, unsigned long off)
{
    return *(const uint64_t *)((const uint8_t *)base + off);
}

static inline uint32_t rd_u32(const void *base, unsigned long off)
{
    return *(const uint32_t *)((const uint8_t *)base + off);
}

static inline void *rd_ptr(const void *base, unsigned long off)
{
    return *(void *const *)((const uint8_t *)base + off);
}

static inline void wr_u64(void *base, unsigned long off, uint64_t v)
{
    *(uint64_t *)((uint8_t *)base + off) = v;
}

static inline void wr_u32(void *base, unsigned long off, uint32_t v)
{
    *(uint32_t *)((uint8_t *)base + off) = v;
}

/* Linux 4.19 struct callback_head (16 bytes) */
struct rkp_callback_head {
    struct rkp_callback_head *next;
    void (*func)(struct rkp_callback_head *head);
};

/* Resolved kernel helper typedefs */
typedef void (*perf_overflow_cb_t)(void *bp, void *data, void *regs);
typedef void *(*reg_user_hwbp_fn_t)(void *attr, perf_overflow_cb_t cb, void *ctx, void *tsk);
typedef void (*unreg_hwbp_fn_t)(void *bp);
typedef int (*task_work_add_fn_t)(void *task, struct rkp_callback_head *twork, int notify);
typedef void *(*kmalloc_fn_t)(size_t size, uint32_t flags);
typedef void (*kfree_fn_t)(const void *p);
typedef void (*mutex_init_fn_t)(void *lock, const char *name, void *key);
typedef void (*mutex_lock_fn_t)(void *lock);
typedef void (*mutex_unlock_fn_t)(void *lock);
typedef void (*rcu_lock_fn_t)(void);
typedef void (*rcu_unlock_fn_t)(void);
typedef void (*sync_rcu_fn_t)(void);
typedef void (*msleep_fn_t)(unsigned int msecs);
typedef void (*put_task_fn_t)(void *tsk);
typedef void *(*get_task_mm_fn_t)(void *tsk);
typedef void (*mmput_fn_t)(void *mm);
typedef void (*down_read_fn_t)(void *sem);
typedef int (*down_read_trylock_fn_t)(void *sem);
typedef void (*up_read_fn_t)(void *sem);
typedef int (*access_process_vm_fn_t)(void *tsk, unsigned long addr, void *buf, int len, unsigned int gup_flags);
typedef unsigned long (*arch_copy_from_user_fn_t)(void *to, const void __user *from, unsigned long n);
typedef unsigned long (*arch_copy_to_user_fn_t)(void __user *to, const void *from, unsigned long n);
typedef void *(*filp_open_fn_t)(const char *filename, int flags, uint16_t mode);
typedef int (*filp_close_fn_t)(void *filp, void *id);
typedef long (*kernel_read_fn_t)(void *file, void *buf, size_t count, long long *pos);
typedef int (*task_pid_nr_ns_fn_t)(void *tsk, int type, void *ns);
typedef void (*user_enable_ss_fn_t)(void *tsk);

extern reg_user_hwbp_fn_t       g_reg_hwbp;
extern unreg_hwbp_fn_t          g_unreg_hwbp;
extern task_work_add_fn_t       g_task_work_add;
extern kmalloc_fn_t             g_kmalloc;
extern kfree_fn_t               g_kfree;
extern mutex_init_fn_t          g_mutex_init;
extern mutex_lock_fn_t          g_mutex_lock;
extern mutex_unlock_fn_t        g_mutex_unlock;
extern rcu_lock_fn_t            g_rcu_read_lock;
extern rcu_unlock_fn_t          g_rcu_read_unlock;
extern sync_rcu_fn_t            g_sync_rcu;
extern msleep_fn_t              g_msleep;
extern put_task_fn_t            g_put_task_struct;
extern get_task_mm_fn_t         g_get_task_mm;
extern mmput_fn_t               g_mmput;
extern down_read_fn_t           g_down_read;
extern down_read_trylock_fn_t   g_down_read_trylock;
extern up_read_fn_t             g_up_read;
extern access_process_vm_fn_t   g_access_process_vm;
extern arch_copy_from_user_fn_t g_copy_from_user;
extern arch_copy_to_user_fn_t   g_copy_to_user;
extern filp_open_fn_t           g_filp_open;
extern filp_close_fn_t          g_filp_close;
extern kernel_read_fn_t         g_kernel_read;
extern task_pid_nr_ns_fn_t      g_task_pid_nr_ns;
extern user_enable_ss_fn_t      g_user_enable_ss;
extern void                    *g_init_task;
extern void                    *g_init_pid_ns;

extern int g_rkpvb_debug;

#define RKPVB_DLOG(fmt, ...) do { \
    if (__atomic_load_n(&g_rkpvb_debug, __ATOMIC_RELAXED)) \
        pr_info(RKPVB_TAG fmt, ##__VA_ARGS__); \
} while (0)

/* In-kernel ELF64 VA resolver for i2d_ASN1_OCTET_STRING */
unsigned long rkpvb_resolve_bp_addr(void *task, void *mm);
void rkpvb_elf_reset_cache(void);

#endif /* _RKPVB_CORE_H_ */
