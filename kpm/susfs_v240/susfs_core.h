/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef _SUSFS_V240_CORE_H_
#define _SUSFS_V240_CORE_H_

#include <common.h>
#include <compiler.h>
#include <hook.h>
#include <kallsyms.h>
#include <kpmodule.h>
#include <kputils.h>
#include <linux/kernel.h>
#include <linux/printk.h>
#include <linux/string.h>

#include "stock_offsets_419.h"
#include "susfs_uapi.h"

/* APatch / KernelPatch 0.14.0 exported symbols */
extern int is_su_allow_uid(uid_t uid);
extern int get_ap_mod_exclude(uid_t uid);

/* Minimal errno constants */
#define SUS_EPERM  1
#define SUS_ENOENT 2
#define SUS_ESRCH  3
#define SUS_EIO    5
#define SUS_EFAULT 14
#define SUS_EINVAL 22
#define SUS_ENOSPC 28

/* Safe kernel pointer sanity check for ARM64 4.19 (VA_BITS=39) */
static inline int sus_kptr_valid(const void *p)
{
    uintptr_t a = (uintptr_t)p;
    return a >= 0xffffff8000000000ULL && a < 0xfffffffffffff000ULL;
}

/* Lightweight non-sleeping atomic spinlock (RCU & kpm_control0 safe) */
typedef struct {
    volatile int locked;
} sus_lock_t;

static inline void sus_lock(sus_lock_t *l)
{
    while (__atomic_test_and_set(&l->locked, __ATOMIC_ACQUIRE)) {
        __asm__ volatile("yield" ::: "memory");
    }
}

static inline void sus_unlock(sus_lock_t *l)
{
    __atomic_clear(&l->locked, __ATOMIC_RELEASE);
}

/* Safe byte-level kernel struct accessors */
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

/* Shared resolved kernel helpers */
typedef unsigned long (*arch_copy_from_user_fn_t)(void *to, const void __user *from, unsigned long n);
typedef int (*kern_path_fn_t)(const char *name, unsigned int flags, void *path_out);
typedef void (*path_put_fn_t)(const void *path);
typedef char *(*d_path_fn_t)(const void *path, char *buf, int buflen);
typedef void (*seq_puts_fn_t)(void *m, const char *s);
typedef void (*seq_putc_fn_t)(void *m, char c);

extern arch_copy_from_user_fn_t g_copy_from_user;
extern kern_path_fn_t g_kern_path;
extern path_put_fn_t g_path_put;
extern d_path_fn_t g_d_path;
extern seq_puts_fn_t g_seq_puts;
extern seq_putc_fn_t g_seq_putc;

extern int g_susfs_log;
extern int g_uid_mode;

#define SUS_LOGI(fmt, ...) do { \
    if (__atomic_load_n(&g_susfs_log, __ATOMIC_RELAXED)) \
        pr_info("susfs_kpm: " fmt, ##__VA_ARGS__); \
} while (0)

/* Shared string & UID helpers */
int sus_str_contains(const char *hay, const char *needle);
int sus_str_starts_with(const char *str, const char *prefix);
void sus_str_copy(char *dst, const char *src, size_t max_len);
int sus_copy_from_user(void *to, const void __user *from, unsigned long n);
int sus_is_target_app(void);
int sus_resolve_path_dev_ino(const char *pathname, uint32_t *out_dev, uint64_t *out_ino, void **out_as);
void sus_set_as_bit(void *as_ptr, int bit);
int sus_test_as_bit(void *as_ptr, int bit);
void sus_parse_uid_csv(const char *csv, uint64_t *bitmap, int *out_count);
int sus_uid_in_bitmap(const uint64_t *bitmap, uint32_t uid);

/* Feature module lifecycle + command dispatchers */
int feat_uname_cmdline_init(void);
void feat_uname_cmdline_exit(void);
int feat_set_uname(const struct st_susfs_uname *req);
int feat_set_cmdline(const struct st_susfs_spoof_cmdline_or_bootconfig *req);
void feat_uname_cmdline_clear(void);
int feat_uname_is_set(void);
int feat_cmdline_is_set(void);

int feat_priority_uid_init(void);
void feat_priority_uid_exit(void);
int feat_set_priority_uid_filter(const char *app_strings);
void feat_priority_uid_clear(void);
int feat_priority_uid_count(void);

int feat_avc_spoof_init(void);
void feat_avc_spoof_exit(void);
int feat_set_avc_spoof(int enabled);
int feat_get_avc_spoof(void);

int feat_sus_path_init(void);
void feat_sus_path_exit(void);
int feat_add_sus_path(const char *pathname);
int feat_add_sus_path_loop(const char *pathname);
int feat_set_sus_path_uid_filter(const char *app_strings);
int feat_add_open_redirect(const struct st_susfs_open_redirect *req);
void feat_sus_path_clear(void);
int feat_sus_path_count(void);
int feat_sus_path_loop_count(void);
int feat_open_redirect_count(void);

int feat_sus_map_init(void);
void feat_sus_map_exit(void);
int feat_add_sus_map(const char *pathname);
void feat_sus_map_clear(void);
int feat_sus_map_count(void);
int feat_sus_map_should_hide_map_files_entry(const char *name, int namlen);

int feat_sus_kstat_init(void);
void feat_sus_kstat_exit(void);
int feat_add_sus_kstat(struct st_susfs_sus_kstat *req);
int feat_update_sus_kstat(struct st_susfs_sus_kstat *req);
int feat_add_sus_kstat_statically(struct st_susfs_sus_kstat *req);
void feat_sus_kstat_clear(void);
int feat_sus_kstat_count(void);

int feat_sus_mount_init(void);
void feat_sus_mount_exit(void);
int feat_set_hide_sus_mnts(int enabled);
int feat_get_hide_sus_mnts(void);

#endif /* _SUSFS_V240_CORE_H_ */
