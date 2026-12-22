/* SPDX-License-Identifier: GPL-2.0-only */
/* Auto-verified stock RMX3370RU 4.19.157-perf+ offsets from live /proc/config.gz + 265 OPLUS flags */
#ifndef _RKPVB_OFFSETS_419_H_
#define _RKPVB_OFFSETS_419_H_

#define OFF_TASK_TI_FLAGS                0UL
#define OFF_TASK_FLAGS                   108UL
#define OFF_TASK_MM                      1408UL
#define OFF_TASK_ACTIVE_MM               1416UL
#define OFF_TASK_EXIT_STATE              1488UL
#define OFF_TASK_PID                     1584UL
#define OFF_TASK_TGID                    1588UL
#define OFF_TASK_GROUP_LEADER            1648UL
#define OFF_TASK_START_TIME              1896UL
#define OFF_TASK_REAL_CRED               2008UL
#define OFF_TASK_CRED                    2016UL
#define OFF_TASK_USAGE                   104UL
#define OFF_TASK_TASKS                   1328UL
#define OFF_TASK_THREAD_GROUP            1760UL
#define OFF_TASK_PAGEFAULT_DISABLED      3112UL /* verified: do_page_fault @ 0x1728290 */
#define OFF_TASK_DBG_SUSPENDED_STEP      4232UL /* verified: breakpoint_handler @ 0x23fdc */
#define OFF_TASK_DBG_BPS_DISABLED        4236UL /* verified: breakpoint_handler @ 0x23f2c */
#define OFF_TASK_DBG_WPS_DISABLED        4240UL /* verified: breakpoint_handler @ 0x23fa8 */
#define OFF_MM_MMAP                      0UL
#define OFF_MM_MMAP_SEM                  104UL
#define OFF_MM_ARG_START                 312UL
#define OFF_MM_ARG_END                   320UL
#define OFF_VMA_VM_START                 0UL
#define OFF_VMA_VM_END                   8UL
#define OFF_VMA_VM_NEXT                  16UL
#define OFF_VMA_VM_FLAGS                 80UL
#define OFF_VMA_VM_PGOFF                 152UL
#define OFF_VMA_VM_FILE                  160UL
#define OFF_FILE_F_PATH_DENTRY           24UL
#define OFF_FILE_F_INODE                 32UL
#define OFF_INODE_I_INO                  64UL
#define OFF_INODE_I_SIZE                 80UL
#define OFF_INODE_I_MTIME_SEC            104UL
#define OFF_INODE_I_MTIME_NSEC           112UL
#define OFF_DENTRY_D_PARENT              24UL
#define OFF_DENTRY_D_NAME_LEN            36UL
#define OFF_DENTRY_D_NAME_NAME           40UL
#define OFF_CRED_UID                     4UL
#define SZ_PERF_EVENT_ATTR           112UL
#define OFF_PEA_TYPE                     0UL
#define OFF_PEA_SIZE                     4UL
#define OFF_PEA_SAMPLE_PERIOD            16UL
#define OFF_PEA_BP_TYPE                  52UL
#define OFF_PEA_BP_ADDR                  56UL
#define OFF_PEA_BP_LEN                   64UL
#define OFF_PT_REGS_X0                   0UL
#define OFF_PT_REGS_PSTATE               264UL
#define SZ_MUTEX                     40UL
#define SZ_CALLBACK_HEAD             16UL

/* ARM64 Linux 4.19 constants verified from arch/arm64/include/asm/ */
#define RKPVB_TIF_SINGLESTEP          21U
#define RKPVB_DBG_SPSR_SS             (1ULL << 21)
#define RKPVB_PSR_MODE_MASK           0x0000000fULL
#define RKPVB_PSR_MODE_EL0t           0x00000000ULL
#define RKPVB_AARCH64_BREAKPOINT_EL0  2ULL
#define RKPVB_ARM_MAX_BRP             16
#define RKPVB_PF_EXITING              0x00000004U
#define RKPVB_VM_EXEC                 0x00000004ULL
#define RKPVB_PERF_TYPE_BREAKPOINT    5U
#define RKPVB_HW_BREAKPOINT_X         4U
#define RKPVB_HW_BREAKPOINT_LEN_4     4ULL
/* perf_event_attr flags word is at offset 40 (right after read_format); bit 2 = pinned */
#define OFF_PEA_FLAGS                 40UL
#define RKPVB_PEA_FLAG_PINNED         (1ULL << 2)

#endif /* _RKPVB_OFFSETS_419_H_ */
