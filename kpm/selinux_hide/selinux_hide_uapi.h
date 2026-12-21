/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * selinux_hide_uapi.h - UAPI for standalone selinux_hide.kpm
 * Uses separate reboot magic 0xFAFAFAFB (no overlap with SuSFS 0xFAFAFAFA).
 */
#ifndef _SELINUX_HIDE_UAPI_H_
#define _SELINUX_HIDE_UAPI_H_

#define SEHIDE_MAGIC1           0xDEADBEEFU
#define SEHIDE_MAGIC2           0xFAFAFAFBU

#define CMD_SEHIDE_GET_STATUS     0x61001U
#define CMD_SEHIDE_SET_ENABLED    0x61002U
#define CMD_SEHIDE_ADD_CONTEXT    0x61003U
#define CMD_SEHIDE_CLEAR_CONTEXTS 0x61004U

#define SEHIDE_MAX_TOKEN_LEN      64

struct st_sehide_status {
    unsigned char enabled;
    unsigned int hooks_active;
    unsigned int blocked_count;
    int err;
};

struct st_sehide_context {
    char token[SEHIDE_MAX_TOKEN_LEN];
    unsigned int custom_count;
    int err;
};

#endif /* _SELINUX_HIDE_UAPI_H_ */
