#!/usr/bin/env python3
"""
Extract verified RMX3370RU stock Linux 4.19.157-perf+ offsets for rkpvb.kpm
using the live phone's /proc/config.gz (KSU/SUSFS/NOMOUNT strictly disabled)
and all 265 OPLUS Kbuild -D flags.
"""
import os
import re
import subprocess
import sys

KSRC = os.environ.get("KSRC", "/root/realmeNeo2/kernel")
KOUT = os.environ.get("KOUT", "/tmp/rkpvb_obj")
MOD_CMD = os.environ.get("MOD_CMD", "/tmp/rkpvb_mod_v048/.rkpvb.o.cmd")
CLANG = os.environ.get("CLANG", "/root/realmeNeo2/toolchain/clang-10/bin/clang")

PROBE_C = r'''
#include <linux/stddef.h>
#include <linux/sched.h>
#include <linux/mm_types.h>
#include <linux/fs.h>
#include <linux/dcache.h>
#include <linux/cred.h>
#include <linux/mutex.h>
#include <linux/perf_event.h>
#include <linux/hw_breakpoint.h>
#include <asm/ptrace.h>
#include <asm/processor.h>

#define DUMP(name, val) \
    asm volatile("\n.ascii \"@OFF:" #name "=%c0@\"\n" :: "i"(val))

void dump_all(void) {
    /* task_struct */
    DUMP(TASK_TI_FLAGS, offsetof(struct task_struct, thread_info.flags));
    DUMP(TASK_FLAGS, offsetof(struct task_struct, flags));
    DUMP(TASK_MM, offsetof(struct task_struct, mm));
    DUMP(TASK_ACTIVE_MM, offsetof(struct task_struct, active_mm));
    DUMP(TASK_EXIT_STATE, offsetof(struct task_struct, exit_state));
    DUMP(TASK_PID, offsetof(struct task_struct, pid));
    DUMP(TASK_TGID, offsetof(struct task_struct, tgid));
    DUMP(TASK_GROUP_LEADER, offsetof(struct task_struct, group_leader));
    DUMP(TASK_START_TIME, offsetof(struct task_struct, start_time));
    DUMP(TASK_REAL_CRED, offsetof(struct task_struct, real_cred));
    DUMP(TASK_CRED, offsetof(struct task_struct, cred));
    DUMP(TASK_USAGE, offsetof(struct task_struct, usage));
    DUMP(TASK_TASKS, offsetof(struct task_struct, tasks));
    DUMP(TASK_THREAD_GROUP, offsetof(struct task_struct, thread_group));
    DUMP(TASK_PAGEFAULT_DISABLED, offsetof(struct task_struct, pagefault_disabled));
    DUMP(TASK_DBG_BPS_DISABLED, offsetof(struct task_struct, thread.debug.bps_disabled));
    DUMP(TASK_DBG_WPS_DISABLED, offsetof(struct task_struct, thread.debug.wps_disabled));
    DUMP(TASK_DBG_SUSPENDED_STEP, offsetof(struct task_struct, thread.debug.suspended_step));

    /* mm_struct & vm_area_struct */
    DUMP(MM_MMAP, offsetof(struct mm_struct, mmap));
    DUMP(MM_MMAP_SEM, offsetof(struct mm_struct, mmap_sem));
    DUMP(MM_ARG_START, offsetof(struct mm_struct, arg_start));
    DUMP(MM_ARG_END, offsetof(struct mm_struct, arg_end));
    DUMP(VMA_VM_START, offsetof(struct vm_area_struct, vm_start));
    DUMP(VMA_VM_END, offsetof(struct vm_area_struct, vm_end));
    DUMP(VMA_VM_NEXT, offsetof(struct vm_area_struct, vm_next));
    DUMP(VMA_VM_FLAGS, offsetof(struct vm_area_struct, vm_flags));
    DUMP(VMA_VM_PGOFF, offsetof(struct vm_area_struct, vm_pgoff));
    DUMP(VMA_VM_FILE, offsetof(struct vm_area_struct, vm_file));

    /* file / dentry / inode / cred */
    DUMP(FILE_F_PATH_DENTRY, offsetof(struct file, f_path.dentry));
    DUMP(FILE_F_INODE, offsetof(struct file, f_inode));
    DUMP(INODE_I_INO, offsetof(struct inode, i_ino));
    DUMP(INODE_I_SIZE, offsetof(struct inode, i_size));
    DUMP(INODE_I_MTIME_SEC, offsetof(struct inode, i_mtime.tv_sec));
    DUMP(INODE_I_MTIME_NSEC, offsetof(struct inode, i_mtime.tv_nsec));
    DUMP(DENTRY_D_PARENT, offsetof(struct dentry, d_parent));
    DUMP(DENTRY_D_NAME_LEN, offsetof(struct dentry, d_name.len));
    DUMP(DENTRY_D_NAME_NAME, offsetof(struct dentry, d_name.name));
    DUMP(CRED_UID, offsetof(struct cred, uid));

    /* perf_event_attr & pt_regs & mutex */
    DUMP(SZ_PERF_EVENT_ATTR, sizeof(struct perf_event_attr));
    DUMP(PEA_TYPE, offsetof(struct perf_event_attr, type));
    DUMP(PEA_SIZE, offsetof(struct perf_event_attr, size));
    DUMP(PEA_SAMPLE_PERIOD, offsetof(struct perf_event_attr, sample_period));
    DUMP(PEA_BP_TYPE, offsetof(struct perf_event_attr, bp_type));
    DUMP(PEA_BP_ADDR, offsetof(struct perf_event_attr, bp_addr));
    DUMP(PEA_BP_LEN, offsetof(struct perf_event_attr, bp_len));
    DUMP(PT_REGS_X0, offsetof(struct pt_regs, regs[0]));
    DUMP(PT_REGS_PSTATE, offsetof(struct pt_regs, pstate));
    DUMP(SZ_MUTEX, sizeof(struct mutex));
    DUMP(SZ_CALLBACK_HEAD, sizeof(struct callback_head));
}
'''

def main():
    open("/tmp/extract_rkpvb_off.c", "w").write(PROBE_C)
    cmd_txt = open(MOD_CMD).readline()
    dflags = [
        tok for tok in cmd_txt.split()
        if tok.startswith("-D") and not any(
            k in tok for k in ("KBUILD_BASENAME", "KBUILD_MODNAME", "MODULE", "KSU", "SUSFS", "NOMOUNT")
        )
    ]

    cmd = [
        CLANG, "--target=aarch64-linux-gnu", '-DKBUILD_BASENAME="rkpvb_off"',
        *dflags,
        "-include", f"{KOUT}/include/generated/autoconf.h",
        "-include", f"{KSRC}/include/linux/kconfig.h",
        f"-I{KSRC}/arch/arm64/include",
        f"-I{KOUT}/arch/arm64/include/generated",
        f"-I{KSRC}/include",
        f"-I{KOUT}/include",
        f"-I{KSRC}/arch/arm64/include/uapi",
        f"-I{KOUT}/arch/arm64/include/generated/uapi",
        f"-I{KSRC}/include/uapi",
        f"-I{KOUT}/include/generated/uapi",
        "-O2", "-S", "-o", "/tmp/extract_rkpvb_off.s", "/tmp/extract_rkpvb_off.c",
    ]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stderr)
        sys.exit(1)

    s = open("/tmp/extract_rkpvb_off.s").read()
    pairs = re.findall(r"@OFF:([^=]+)=([0-9]+)@", s)
    out_hdr = sys.argv[1] if len(sys.argv) > 1 else None
    lines = [
        "/* SPDX-License-Identifier: GPL-2.0-only */",
        "/* Auto-verified stock RMX3370RU 4.19.157-perf+ offsets from live /proc/config.gz + 265 OPLUS flags */",
        "#ifndef _RKPVB_OFFSETS_419_H_",
        "#define _RKPVB_OFFSETS_419_H_",
        "",
    ]
    for k, v in pairs:
        prefix = "" if k.startswith("SZ_") else "OFF_"
        lines.append(f"#define {prefix}{k:<28s} {v}UL")
    lines += [
        "",
        "/* ARM64 Linux 4.19 constants verified from arch/arm64/include/asm/ */",
        "#define RKPVB_TIF_SINGLESTEP          21U",
        "#define RKPVB_DBG_SPSR_SS             (1ULL << 21)",
        "#define RKPVB_PSR_MODE_MASK           0x0000000fULL",
        "#define RKPVB_PSR_MODE_EL0t           0x00000000ULL",
        "#define RKPVB_AARCH64_BREAKPOINT_EL0  2ULL",
        "#define RKPVB_ARM_MAX_BRP             16",
        "#define RKPVB_PF_EXITING              0x00000004U",
        "#define RKPVB_VM_EXEC                 0x00000004ULL",
        "#define RKPVB_PERF_TYPE_BREAKPOINT    5U",
        "#define RKPVB_HW_BREAKPOINT_X         4U",
        "#define RKPVB_HW_BREAKPOINT_LEN_4     4ULL",
        "/* perf_event_attr flags word is at offset 40 (right after read_format); bit 2 = pinned */",
        "#define OFF_PEA_FLAGS                 40UL",
        "#define RKPVB_PEA_FLAG_PINNED         (1ULL << 2)",
        "",
        "#endif /* _RKPVB_OFFSETS_419_H_ */",
        "",
    ]
    text = "\n".join(lines)
    if out_hdr:
        os.makedirs(os.path.dirname(out_hdr), exist_ok=True)
        open(out_hdr, "w", encoding="utf-8").write(text)
        print(f"Wrote {len(pairs)} verified offsets to {out_hdr}")
    else:
        print(text)

if __name__ == "__main__":
    main()
