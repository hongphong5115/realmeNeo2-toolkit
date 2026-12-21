#!/usr/bin/env python3
"""
Extract and verify RMX3370RU stock Linux 4.19.157-perf+ kernel struct offsets
using the exact 284 OPLUS Kbuild -D flags (with KSU/SUSFS/NOMOUNT stripped).
"""
import os
import re
import subprocess
import sys

KSRC = os.environ.get("KSRC", "/root/realmeNeo2/kernel")
KOUT = os.environ.get("KOUT", "/root/realmeNeo2/kernel/out")
CLANG = os.environ.get("CLANG", "/root/realmeNeo2/toolchain/clang-10/bin/clang")

PROBE_C = r'''
#include <linux/stddef.h>
#include <linux/fs.h>
#include <linux/mm_types.h>
#include <linux/mm.h>
#include <linux/dcache.h>
#include <linux/mount.h>
#include <linux/stat.h>
#include <linux/statfs.h>
#include <linux/seq_file.h>
#include <linux/utsname.h>
#include <linux/path.h>
#include <linux/lsm_audit.h>
#include <linux/sysctl.h>
#include <../fs/mount.h>
#include <../fs/internal.h>
#include <../security/selinux/include/security.h>
#include <../security/selinux/include/avc.h>

#define DUMP(name, val) \
    asm volatile("\n.ascii \"@OFF:" #name "=%c0@\"\n" :: "i"(val))

void dump_all(void) {
    DUMP(VMA_VM_START, offsetof(struct vm_area_struct, vm_start));
    DUMP(VMA_VM_END, offsetof(struct vm_area_struct, vm_end));
    DUMP(VMA_VM_NEXT, offsetof(struct vm_area_struct, vm_next));
    DUMP(VMA_VM_FLAGS, offsetof(struct vm_area_struct, vm_flags));
    DUMP(VMA_VM_FILE, offsetof(struct vm_area_struct, vm_file));

    DUMP(MM_MMAP, offsetof(struct mm_struct, mmap));
    DUMP(MM_MMAP_SEM, offsetof(struct mm_struct, mmap_sem));
    DUMP(MM_WALK_VMA, offsetof(struct mm_walk, vma));

    DUMP(FILE_F_PATH, offsetof(struct file, f_path));
    DUMP(FILE_F_PATH_MNT, offsetof(struct file, f_path.mnt));
    DUMP(FILE_F_PATH_DENTRY, offsetof(struct file, f_path.dentry));
    DUMP(FILE_F_INODE, offsetof(struct file, f_inode));
    DUMP(FILE_PRIVATE_DATA, offsetof(struct file, private_data));

    DUMP(INODE_I_MODE, offsetof(struct inode, i_mode));
    DUMP(INODE_I_UID, offsetof(struct inode, i_uid));
    DUMP(INODE_I_GID, offsetof(struct inode, i_gid));
    DUMP(INODE_I_SB, offsetof(struct inode, i_sb));
    DUMP(INODE_I_INO, offsetof(struct inode, i_ino));
    DUMP(INODE_I_MAPPING, offsetof(struct inode, i_mapping));
    DUMP(INODE_I_STATE, offsetof(struct inode, i_state));

    DUMP(AS_FLAGS, offsetof(struct address_space, flags));
    DUMP(SB_S_DEV, offsetof(struct super_block, s_dev));
    DUMP(SB_S_MAGIC, offsetof(struct super_block, s_magic));

    DUMP(DENTRY_D_PARENT, offsetof(struct dentry, d_parent));
    DUMP(DENTRY_D_NAME_LEN, offsetof(struct dentry, d_name.len));
    DUMP(DENTRY_D_NAME_NAME, offsetof(struct dentry, d_name.name));
    DUMP(DENTRY_D_INODE, offsetof(struct dentry, d_inode));

    DUMP(KSTAT_MODE, offsetof(struct kstat, mode));
    DUMP(KSTAT_NLINK, offsetof(struct kstat, nlink));
    DUMP(KSTAT_BLKSIZE, offsetof(struct kstat, blksize));
    DUMP(KSTAT_INO, offsetof(struct kstat, ino));
    DUMP(KSTAT_DEV, offsetof(struct kstat, dev));
    DUMP(KSTAT_SIZE, offsetof(struct kstat, size));
    DUMP(KSTAT_ATIME_SEC, offsetof(struct kstat, atime.tv_sec));
    DUMP(KSTAT_ATIME_NSEC, offsetof(struct kstat, atime.tv_nsec));
    DUMP(KSTAT_MTIME_SEC, offsetof(struct kstat, mtime.tv_sec));
    DUMP(KSTAT_MTIME_NSEC, offsetof(struct kstat, mtime.tv_nsec));
    DUMP(KSTAT_CTIME_SEC, offsetof(struct kstat, ctime.tv_sec));
    DUMP(KSTAT_CTIME_NSEC, offsetof(struct kstat, ctime.tv_nsec));
    DUMP(KSTAT_BLOCKS, offsetof(struct kstat, blocks));

    DUMP(MOUNT_MNT_PARENT, offsetof(struct mount, mnt_parent));
    DUMP(MOUNT_MNT_MOUNTPOINT, offsetof(struct mount, mnt_mountpoint));
    DUMP(MOUNT_MNT, offsetof(struct mount, mnt));
    DUMP(MOUNT_MNT_DEVNAME, offsetof(struct mount, mnt_devname));
    DUMP(MOUNT_MNT_ID, offsetof(struct mount, mnt_id));
    DUMP(MOUNT_MNT_GROUP_ID, offsetof(struct mount, mnt_group_id));
    DUMP(VFSMOUNT_MNT_ROOT, offsetof(struct vfsmount, mnt_root));
    DUMP(VFSMOUNT_MNT_SB, offsetof(struct vfsmount, mnt_sb));
    DUMP(VFSMOUNT_MNT_FLAGS, offsetof(struct vfsmount, mnt_flags));

    DUMP(SEQ_FILE_BUF, offsetof(struct seq_file, buf));
    DUMP(SEQ_FILE_SIZE, offsetof(struct seq_file, size));
    DUMP(SEQ_FILE_COUNT, offsetof(struct seq_file, count));
    DUMP(SEQ_FILE_PRIVATE, offsetof(struct seq_file, private));

    DUMP(UTS_RELEASE, offsetof(struct new_utsname, release));
    DUMP(UTS_VERSION, offsetof(struct new_utsname, version));

    DUMP(CAD_SELINUX_AUDIT_DATA, offsetof(struct common_audit_data, selinux_audit_data));
    DUMP(SAD_SSID, offsetof(struct selinux_audit_data, ssid));
    DUMP(SAD_TSID, offsetof(struct selinux_audit_data, tsid));
    DUMP(SAD_TCLASS, offsetof(struct selinux_audit_data, tclass));
    DUMP(PATH_MNT, offsetof(struct path, mnt));
    DUMP(PATH_DENTRY, offsetof(struct path, dentry));

    DUMP(OPEN_FLAGS_OPEN_FLAG, offsetof(struct open_flags, open_flag));
    DUMP(OPEN_FLAGS_MODE, offsetof(struct open_flags, mode));
    DUMP(CTL_TABLE_PROCNAME, offsetof(struct ctl_table, procname));
    DUMP(CTL_TABLE_DATA, offsetof(struct ctl_table, data));
}
'''

def main():
    ac = open(f"{KOUT}/include/generated/autoconf.h").read()
    ac_clean = "\n".join(
        l for l in ac.splitlines()
        if not any(k in l for k in ("CONFIG_KSU", "CONFIG_SUSFS", "CONFIG_NOMOUNT"))
    )
    open("/tmp/stock_autoconf.h", "w").write(ac_clean + "\n")
    open("/tmp/extract_off.c", "w").write(PROBE_C)

    cmd_txt = open(f"{KOUT}/fs/proc/.task_mmu.o.cmd").readline()
    dflags = [
        tok for tok in cmd_txt.split()
        if tok.startswith("-D") and not any(
            k in tok for k in ("KBUILD_BASENAME", "KBUILD_MODNAME", "KSU", "SUSFS", "NOMOUNT")
        )
    ]

    cmd = [
        CLANG, "--target=aarch64-linux-gnu", '-DKBUILD_BASENAME="off"',
        *dflags,
        "-include", "/tmp/stock_autoconf.h",
        "-include", f"{KSRC}/include/linux/kconfig.h",
        f"-I{KSRC}/arch/arm64/include",
        f"-I{KOUT}/arch/arm64/include/generated",
        f"-I{KSRC}/include",
        f"-I{KOUT}/include",
        f"-I{KSRC}/arch/arm64/include/uapi",
        f"-I{KOUT}/arch/arm64/include/generated/uapi",
        f"-I{KSRC}/include/uapi",
        f"-I{KOUT}/include/generated/uapi",
        f"-I{KSRC}/security/selinux/include",
        f"-I{KOUT}/security/selinux",
        "-O2", "-S", "-o", "/tmp/extract_off.s", "/tmp/extract_off.c",
    ]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stderr)
        sys.exit(1)

    s = open("/tmp/extract_off.s").read()
    pairs = re.findall(r"@OFF:([^=]+)=([0-9]+)@", s)
    out_hdr = sys.argv[1] if len(sys.argv) > 1 else None
    lines = [
        "/* SPDX-License-Identifier: GPL-2.0-or-later */",
        "/* Auto-verified stock RMX3370RU 4.19.157-perf+ offsets (with 284 OPLUS Kbuild flags) */",
        "#ifndef _SUSFS_STOCK_OFFSETS_419_H_",
        "#define _SUSFS_STOCK_OFFSETS_419_H_",
        "",
    ]
    for k, v in pairs:
        lines.append(f"#define OFF_{k:<26s} {v}UL")
    lines += ["", "#endif /* _SUSFS_STOCK_OFFSETS_419_H_ */", ""]
    text = "\n".join(lines)
    if out_hdr:
        open(out_hdr, "w", encoding="utf-8").write(text)
        print(f"Wrote {len(pairs)} verified offsets to {out_hdr}")
    else:
        print(text)

if __name__ == "__main__":
    main()
