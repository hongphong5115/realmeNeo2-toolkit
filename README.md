# Realme GT Neo 2 (`RMX3370` / `bitra`) — Build, Flash & Recovery Toolkit

Self-contained scripts, manifests, configs, and recovery notes for **Realme GT Neo 2 (`RMX3370RU` / `bitra`)** running **Android 13 / Realme UI 4.0 (`RMX3370_13.1.0.1100`)**, Linux `4.19.157`.

- **Kernel Repository:** [`hongphong5115/android_kernel_realme_sm8250`](https://github.com/hongphong5115/android_kernel_realme_sm8250)
- **Prebuilt Kernel Releases (Zips, `boot.img`, Stock `dtbo`/`vbmeta` & SHA-256):**
  - **Latest — Full 4.19 SukiSU-Nova Backport `r6` (`feat/sukisu-nova-419-full`):** [`v4.19.157-rui4-sukisu-419-full-r6`](https://github.com/hongphong5115/android_kernel_realme_sm8250/releases/tag/v4.19.157-rui4-sukisu-419-full-r6) *(AnyKernel3 zip auto-disables AVB 2.0 `flags |= 0x02` on `vbmeta*` in TWRP before flashing, 1:1 stock RMX3370 `/proc/version` banner `#1 SMP PREEMPT Mon Oct 14 18:50:16 CST 2024`, NoMount `v2.4.0` [protocol `24`], all 11 Teamwork audit fixes, `0` leaked `/proc/kallsyms` symbols + 4 restored core symbols, KPM `kpimg v0xe00`, SUSFS `v2.4.0`)*
  - **Stable Baseline (`feat/sukisu-nova-susfs-nomount`):** [`v4.19.157-rui4-sukisu-kpm`](https://github.com/hongphong5115/android_kernel_realme_sm8250/releases/tag/v4.19.157-rui4-sukisu-kpm)
  - **Clean 1:1 Stock-Aligned (`feat/bitra-rui4-clean`):** [`v4.19.157-rui4-1to1-clean`](https://github.com/hongphong5115/android_kernel_realme_sm8250/releases/tag/v4.19.157-rui4-1to1-clean)

---

## What Is Included

| Path | Purpose |
| :--- | :--- |
| [tools/edl/edl_flash.py](tools/edl/edl_flash.py) | Fast-polling (`0.15s`) Qualcomm EDL 9008 flasher using QPST `QSaharaServer.exe` & `fh_loader.exe` (beats the 10-second EDL Sahara timeout) |
| [edl/rawprogram_phase1_test.xml](edl/rawprogram_phase1_test.xml) | EDL LUN4 XML to flash custom `boot.img`, disabled `vbmeta*`, and stock `dtbo.img` |
| [edl/rawprogram_restore_stock.xml](edl/rawprogram_restore_stock.xml) | EDL LUN4 XML to restore stock `boot.img` & `dtbo.img` |
| [anykernel/anykernel.sh](anykernel/anykernel.sh) | Verified Image-only AnyKernel3 script for RMX3370 (preserves stock `dtb` & `dtbo`, auto-disables AVB 2.0 `flags \|= 0x02` on `vbmeta*` in TWRP before flashing) |
| [stock/stock.config](stock/stock.config) | Extracted stock `/proc/config.gz` (`RMX3370_13.1.0.1100`, 6,648 lines) |
| [stock/boot_info.txt](stock/boot_info.txt) | Exact `unpack_bootimg` v2 header layout & cmdline |
| [stock/boot_mkbootimg_args.example.txt](stock/boot_mkbootimg_args.example.txt) | Portable `mkbootimg.py` flags to repack a v2 `boot.img` matching stock |
| [fixes/icm4x6xa_0_platform.orient.fixed](fixes/icm4x6xa_0_platform.orient.fixed) | Sensor orientation fix (`+x, -y, -z`) for inverted Z-axis after CN→RU conversion |
| [scripts/setup_tools.ps1](scripts/setup_tools.ps1) | Downloads Windows `platform-tools`, `payload-dumper-go`, `AnyKernel3`, `mkbootimg`, and `kptools-linux` + `kpimg` into `tools/` |
| [scripts/setup_wsl_toolchain.sh](scripts/setup_wsl_toolchain.sh) | Installs Ubuntu 22.04 build deps, ZyC Clang `10.0.1-20220724`, and clones the kernel repo |
| [scripts/build_and_pack.sh](scripts/build_and_pack.sh) | One-command kernel build (1:1 stock RMX3370 banner + `KSU_PREINIT`), `kpimg v0xe00` patch, and Image-only AnyKernel3 packaging |
| [kpm/susfs_v240/](kpm/susfs_v240/) | Clean-room Simonpunk SuSFS `v2.4.0` KernelPatch Module (`SuSFS.kpm`, `gki-android16-6.12` HEAD ABI: 6/6 `sus_map` channels, deep VFS `inode_permission2` + `d_instantiate`/`d_instantiate_new` realtime `sus_path_loop` + `inotify`, inode-level `do_filp_open` `open_redirect`, `vfsmnt->mnt_root` bind-mount hiding, 3/3 `spoof_uname`, `ssid+tsid` AVC spoofing, allowlist `sus_path_uid_filter`) with 65 verified OPLUS `4.19.157-perf+` struct offsets ([scripts/extract_stock_offsets.py](scripts/extract_stock_offsets.py)) |
| [kpm/selinux_hide/](kpm/selinux_hide/) | Standalone `selinux_hide.kpm` (`author=APatch Modules Team`) blocking root-framework SELinux context oracles (`magisk`, `magisk_file`, `xposed_*`, `lsposed_file`, `ksu`, `adbroot`, + up to 32 runtime custom tokens), raw `/sys/fs/selinux/policy` reads, & `policyload` via 7 non-overlapping 4.19 hooks (safe alongside APatch built-in `Hide SELinux modification` and `nomount-v2.4.0.kpm`) |
| [userspace/ksu_susfs/](userspace/ksu_susfs/) | Zero-dependency static AArch64 `ksu_susfs` CLI speaking Simonpunk `v2.4.0` `reboot` ABI + `selinux_hide` control + `/data/system/packages.list` resolver + SukiSU-Nova `FSUS v1` decoder |
| [modules/susfs4ksu/](modules/susfs4ksu/) | Lightweight APatch Module (`id=susfs4ksu`) providing 4-stage Auto-Start boot scripts + `ksu_susfs` & `susfs_ctl` + `action.sh` |
| [android/susfs_manager/](android/susfs_manager/) | Native Jetpack Compose Android APK (`org.susfs.manager`) using pure `top.yukonga.miuix` (`0.9.5-rc06`, Dark OLED) + `libsu` `6.0.0`, launched solely via APatch `action.sh` |
| [scripts/build_susfs_v240.sh](scripts/build_susfs_v240.sh) | Builds `out/kpm/SuSFS.kpm`; `scripts/build_selinux_hide_kpm.sh` builds `out/kpm/selinux_hide.kpm`; `scripts/build_ksu_susfs.sh` builds `out/bin/ksu_susfs`; `scripts/build_susfs4ksu_module.sh` packages `out/modules/susfs4ksu-v2.4.0.zip`; `scripts/build_susfs_apk.ps1` builds & signs `out/apk/SuSFS-v2.4.0-release.apk` |
| [docs/susfs_configuration_guide.md](docs/susfs_configuration_guide.md) | Complete Vietnamese configuration & toggle reference covering all 9 `org.susfs.manager` tabs, CLI options (`open_redirect`, `selinux_hide add/clear`), and APatch + `nomount` coexistence rules |

---

## Quick Setup (Clean Machine)

1. **Populate local Windows tools:**
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup_tools.ps1
   ```
2. **Setup Ubuntu 22.04 WSL2 toolchain & clone kernel:**
   ```bash
   bash ./scripts/setup_wsl_toolchain.sh
   ```
3. **Build & package KPM-enabled AnyKernel3 zip:**
   ```bash
   bash ./scripts/build_and_pack.sh
   ```

---

## Flashing Rules & Critical Warnings

### 1. TWRP Flashing (`adb reboot recovery`)
- **NEVER write or `adb push` files to `/sdcard/` or `/data/` while booted in TWRP.** TWRP runs a newer kernel that creates F2FS inodes with `i_extra_isize = 48`, whereas Android 13 Linux `4.19.157` enforces `max: 36` and aborts with `EUCLEAN (Structure needs cleaning)` — making Windows MTP appear empty.
- Always push zips to RAM (`/tmp/`), flash, delete `/data/media/0/TWRP` and `/data/recovery`, `sync`, and unmount `/data` before rebooting:
  ```powershell
  .\tools\platform-tools\adb.exe push .\out\realmeNeo2-rui4-sukisu-419-full-4.19.157.zip /tmp/kernel.zip
  .\tools\platform-tools\adb.exe shell "twrp install /tmp/kernel.zip"
  .\tools\platform-tools\adb.exe shell "rm -rf /data/media/0/TWRP /data/recovery; sync; umount /data 2>/dev/null || umount -l /data 2>/dev/null || true"
  .\tools\platform-tools\adb.exe reboot
  ```
- Keep AnyKernel3 packages **Image-only** (do not replace stock `dtb` or `dtbo`).

### 2. EDL 9008 Recovery (`tools/edl/edl_flash.py`)
- Proprietary Qualcomm/OPLUS Sahara Firehose binaries are **not** included in this repository. Place your device's programmer at `tools\edl\prog_firehose_ddr4_fwupdate.elf` and ensure QPST is installed (`C:\Program Files (x86)\Qualcomm\QPST\bin`).
- Because RMX3370 EDL times out after ~10 seconds without Sahara activity, start the polling script **before** entering 9008 mode:
  ```powershell
  python .\tools\edl\edl_flash.py --search-path .\out\edl_flash --xml rawprogram_restore_stock.xml --reset
  ```

### 3. CN (`21615`) → RU (`21619`) Inverted Camera / Accelerometer Fix
If the accelerometer Z-axis reads `-9.89` when lying face-up and Camera UI renders upside-down (`icm4x6xa`), back up `/mnt/vendor/persist/sensors/registry/registry/icm4x6xa_0_platform.orient` outside the registry directory, copy `fixes/icm4x6xa_0_platform.orient.fixed` in its place (`chown system:system`, `chmod 600`, `chcon u:object_r:vendor_persist_sensors_file:s0`), and reboot Android so the ADSP sensor hub reloads it.
