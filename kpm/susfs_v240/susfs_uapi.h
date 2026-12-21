/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Clean-room Simonpunk SuSFS v2.4.0 UAPI definitions
 * Matches gitlab.com/simonpunk/susfs4ksu (gki-android12-5.10, v2.4.0) ABI.
 */
#ifndef _SUSFS_V240_UAPI_H_
#define _SUSFS_V240_UAPI_H_

#if !defined(__KERNEL__) && !defined(KSU_SUSFS_NOSTDLIB)
#include <stdint.h>
#include <stdbool.h>
#endif

#define SUSFS_VERSION_STR              "v2.4.0"
#define SUSFS_VARIANT_STR              "NON-GKI"

/* reboot(2) supercall magic */
#define KSU_INSTALL_MAGIC1             0xDEADBEEFU
#define SUSFS_MAGIC                    0xFAFAFAFAU

/* Active SuSFS v2.4.0 Command IDs */
#define CMD_SUSFS_ADD_SUS_PATH                     0x55550U
#define CMD_SUSFS_ADD_SUS_PATH_LOOP                0x55553U
#define CMD_SUSFS_SET_SUS_PATH_UID_FILTER          0x55554U
#define CMD_SUSFS_HIDE_SUS_MNTS_FOR_NON_SU_PROCS   0x55561U
#define CMD_SUSFS_ADD_SUS_KSTAT                    0x55570U
#define CMD_SUSFS_UPDATE_SUS_KSTAT                 0x55571U
#define CMD_SUSFS_ADD_SUS_KSTAT_STATICALLY         0x55572U
#define CMD_SUSFS_SET_UNAME                        0x55590U
#define CMD_SUSFS_ENABLE_LOG                       0x555A0U
#define CMD_SUSFS_SET_CMDLINE_OR_BOOTCONFIG        0x555B0U
#define CMD_SUSFS_ADD_OPEN_REDIRECT                0x555C0U
#define CMD_SUSFS_SHOW_VERSION                     0x555E1U
#define CMD_SUSFS_SHOW_ENABLED_FEATURES            0x555E2U
#define CMD_SUSFS_SHOW_VARIANT                     0x555E3U
#define CMD_SUSFS_ENABLE_AVC_LOG_SPOOFING          0x60010U
#define CMD_SUSFS_ADD_SUS_MAP                      0x60020U
#define CMD_SUSFS_SET_PRIORITY_UID_FILTER          0x60030U

/* KPM-extension maintenance commands (outside Simonpunk range) */
#define CMD_SUSFS_KPM_CLEAR_ALL                    0x60100U
#define CMD_SUSFS_KPM_SET_UID_MODE                 0x60101U

#define SUSFS_MAX_LEN_PATHNAME                     256
#define SUSFS_FAKE_CMDLINE_OR_BOOTCONFIG_SIZE      8192
#define SUSFS_ENABLED_FEATURES_SIZE                8192
#define SUSFS_MAX_VERSION_BUFSIZE                  16
#define SUSFS_MAX_VARIANT_BUFSIZE                  16
#define SUSFS_NEW_UTS_LEN                          64
#define SUSFS_APP_STR_BUF_SIZE                     65535

#define SUSFS_UID_FILTER_MIN_UID                   10000U
#define SUSFS_UID_FILTER_MAX_UID                   19999U
#define SUSFS_UID_FILTER_UID_NUM                   (SUSFS_UID_FILTER_MAX_UID - SUSFS_UID_FILTER_MIN_UID + 1U)
#define SUSFS_UID_BITMAP_WORDS                     ((SUSFS_UID_FILTER_UID_NUM + 63U) / 64U)

/* address_space->flags high bits (64-bit ARM64) */
#define AS_FLAGS_SUS_PATH                          33
#define AS_FLAGS_SUS_MOUNT                         34
#define AS_FLAGS_SUS_KSTAT                         35
#define AS_FLAGS_OPEN_REDIRECT                     36
#define AS_FLAGS_SUS_MAP                           39

/* Kstat spoof field bitmask */
#define KSTAT_SPOOF_INO                            (1 << 0)
#define KSTAT_SPOOF_DEV                            (1 << 1)
#define KSTAT_SPOOF_NLINK                          (1 << 2)
#define KSTAT_SPOOF_SIZE                           (1 << 3)
#define KSTAT_SPOOF_ATIME_TV_SEC                   (1 << 4)
#define KSTAT_SPOOF_ATIME_TV_NSEC                  (1 << 5)
#define KSTAT_SPOOF_MTIME_TV_SEC                   (1 << 6)
#define KSTAT_SPOOF_MTIME_TV_NSEC                  (1 << 7)
#define KSTAT_SPOOF_CTIME_TV_SEC                   (1 << 8)
#define KSTAT_SPOOF_CTIME_TV_NSEC                  (1 << 9)
#define KSTAT_SPOOF_BLOCKS                         (1 << 10)
#define KSTAT_SPOOF_BLKSIZE                        (1 << 11)

enum susfs_open_redirect_uid_scheme {
    UID_NON_APP_PROC = 0,
    UID_ROOT_PROC_EXCEPT_SU_PROC = 1,
    UID_NON_SU_PROC = 2,
    UID_UMOUNTED_APP_PROC = 3,
    UID_UMOUNTED_PROC = 4,
};

enum susfs_apatch_uid_mode {
    SUSFS_UID_MODE_NON_SU_APP = 0,
    SUSFS_UID_MODE_EXCLUDE_ONLY = 1,
};

/* --- Simonpunk v2.4.0 exact UAPI structs --- */

struct st_susfs_sus_path {
    char target_pathname[SUSFS_MAX_LEN_PATHNAME];
    int err;
};

struct st_susfs_sus_path_uid_filter {
    char app_strings[SUSFS_APP_STR_BUF_SIZE];
    int err;
};

struct st_susfs_hide_sus_mnts_for_non_su_procs {
    unsigned char enabled;
    int err;
};

struct st_susfs_sus_kstat {
    unsigned char is_statically;
    unsigned long target_ino;
    char target_pathname[SUSFS_MAX_LEN_PATHNAME];
    unsigned long spoofed_ino;
    unsigned long spoofed_dev;
    unsigned int spoofed_nlink;
    long long spoofed_size;
    long spoofed_atime_tv_sec;
    unsigned long spoofed_atime_tv_nsec;
    long spoofed_mtime_tv_sec;
    unsigned long spoofed_mtime_tv_nsec;
    long spoofed_ctime_tv_sec;
    unsigned long spoofed_ctime_tv_nsec;
    long long spoofed_blocks;
    unsigned long spoofed_blksize;
    int flags;
    int err;
};

struct st_susfs_uname {
    char release[SUSFS_NEW_UTS_LEN + 1];
    char version[SUSFS_NEW_UTS_LEN + 1];
    int err;
};

struct st_susfs_log {
    unsigned char enabled;
    int err;
};

struct st_susfs_spoof_cmdline_or_bootconfig {
    char fake_cmdline_or_bootconfig[SUSFS_FAKE_CMDLINE_OR_BOOTCONFIG_SIZE];
    int err;
};

struct st_susfs_open_redirect {
    char target_pathname[SUSFS_MAX_LEN_PATHNAME];
    char redirected_pathname[SUSFS_MAX_LEN_PATHNAME];
    int uid_scheme;
    int err;
};

struct st_susfs_sus_map {
    char target_pathname[SUSFS_MAX_LEN_PATHNAME];
    int err;
};

struct st_susfs_priority_uid_filter {
    char app_strings[SUSFS_APP_STR_BUF_SIZE];
    int err;
};

struct st_susfs_avc_log_spoofing {
    unsigned char enabled;
    int err;
};

struct st_susfs_enabled_features {
    char enabled_features[SUSFS_ENABLED_FEATURES_SIZE];
    int err;
};

struct st_susfs_variant {
    char susfs_variant[SUSFS_MAX_VARIANT_BUFSIZE];
    int err;
};

struct st_susfs_version {
    char susfs_version[SUSFS_MAX_VERSION_BUFSIZE];
    int err;
};

struct st_susfs_kpm_uid_mode {
    int mode;
    int err;
};

#endif /* _SUSFS_V240_UAPI_H_ */
