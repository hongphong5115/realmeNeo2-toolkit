# Realme GT Neo 2 (`RMX3370` / `bitra`) — Build, Flash & Recovery Toolkit

Self-contained scripts, manifests, configs, and recovery notes for **Realme GT Neo 2 (`RMX3370RU` / `bitra`)** running **Android 13 / Realme UI 4.0 (`RMX3370_13.1.0.1100`)**, Linux `4.19.157`.

- **Kernel Repository:** [`hongphong5115/android_kernel_realme_sm8250`](https://github.com/hongphong5115/android_kernel_realme_sm8250)
- **Prebuilt Kernel Releases (Image-only AnyKernel3 Zips & SHA-256):**
  - **Latest — `r8` (`feat/sukisu-nova-419-full`):** [`v4.19.157-rui4-sukisu-419-full-r8`](https://github.com/hongphong5115/android_kernel_realme_sm8250/releases/tag/v4.19.157-rui4-sukisu-419-full-r8) *(Everything in `r7` **+** overnight idle/Wi-Fi fix via `qcacld-3.0` `rx_wakelock_timeout=0`, `PANIC_ON_BUG=n`, and IRQ-safe `boeffla_wl_blocker v1.1.0` blocking `qcom_rx_wakelock`; enables `WQ_POWER_EFFICIENT_DEFAULT`, `PM_WAKELOCKS_GC`, default TCP `BBR` + `Westwood`/`FQ`/`FQ_CODEL`/`CAKE`, kernel `WireGuard` + ARM64 NEON `ChaCha20`/`Poly1305` + `CRC32` CE, `IP_SET`/`XT_SET`/`TTL`/`HL`, `MGLRU` default enabled, `ISO9660`/`UDF`/`SquashFS`/`CUSE`/`F2FS_FS_COMPRESSION`/`LZ4HC`, `BT_RFCOMM`/`BNEP`/`HIDP`, USB `CH341`/`PL2303`/`RNDIS_HOST` + `UAC1` + extra HID controllers; trims `SCHED_AUTOGROUP`, `SMACK`, `APPARMOR`, `SLUB_DEBUG`, `KMALLOC_DEBUG`, `VMALLOC_DEBUG`, `DEBUG_LIST`, `SCHEDSTATS` while preserving 100% `r7` stealth, 1:1 stock banner & `/proc/config.gz`, `34/34` SLPI sensors, and KPM `kpimg v0xe00`)*
  - **Conservative Baseline — `r7` (`feat/sukisu-nova-susfs-nomount`):** [`v4.19.157-rui4-sukisu-419-full-r7`](https://github.com/hongphong5115/android_kernel_realme_sm8250/releases/tag/v4.19.157-rui4-sukisu-419-full-r7) *(Fixes all SLPI sensors — Light, Proximity, Magnetometer, Compass, Rear Light — by aligning `oplus_sensor_devinfo` `SOURCE_NUM=3` to stock `6792`-byte `SMEM_SENSOR`; Image-only AnyKernel3 zip auto-disables AVB 2.0 `flags |= 0x02` on `vbmeta*` in TWRP, 1:1 stock RMX3370 `/proc/version` banner `#1 SMP PREEMPT Mon Oct 14 18:50:16 CST 2024`, NoMount `v2.4.0` [protocol `24`], all 11 Teamwork audit fixes, `0` leaked `/proc/kallsyms` symbols + 4 restored core symbols, KPM `kpimg v0xe00`, SUSFS `v2.4.0`)*
  - **Previous Stable Baseline Tag:** [`v4.19.157-rui4-sukisu-kpm`](https://github.com/hongphong5115/android_kernel_realme_sm8250/releases/tag/v4.19.157-rui4-sukisu-kpm) *(NoMount `v2.3.1` + SUSFS `v2.4.0` + KPM)*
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

### 4. Systemless Soter Removal (`modules/soter_remover` + SuSFS)
- **Build module zip:**
  ```bash
  bash ./scripts/build_soter_remover.sh
  ```
  Outputs `out/modules/soter_remover-v1.0.0.zip` and `out/modules/SHA256SUMS.txt`.
- **Two-layer hiding (zero `resetprop`, zero bind-mount, zero `cryptoeng` crash-loop):**
  1. **NoMount VFS (`soter_remover` module):** Globally whites out `/system_ext/app/SoterService` + 5 HAL files, redirects stripped `/vendor/etc/vintf/manifest.xml` and `/system/etc/vintf/compatibility_matrix.device.xml`, and stops `soter-1-0` natively (`ctl.stop`). Check live status anytime with `su -c soterctl status`.
  2. **SuSFS `SUS Paths` (app UID `>= 10000` only):** Add these **11 paths** in **SukiSU-Nova → SuSFS → `SUS Paths`** (with `Auto Start` enabled) so detectors cannot see the client stubs or firmware while `/odm/bin/hw/vendor.oplus.hardware.cryptoeng@1.0-service` stays healthy:
     ```text
     /vendor/lib/vendor.qti.hardware.soter@1.0.so
     /vendor/lib64/vendor.qti.hardware.soter@1.0.so
     /vendor/firmware_mnt/image/soter64.mdt
     /vendor/firmware_mnt/image/soter64.b00
     /vendor/firmware_mnt/image/soter64.b01
     /vendor/firmware_mnt/image/soter64.b02
     /vendor/firmware_mnt/image/soter64.b03
     /vendor/firmware_mnt/image/soter64.b04
     /vendor/firmware_mnt/image/soter64.b05
     /vendor/firmware_mnt/image/soter64.b06
     /vendor/firmware_mnt/image/soter64.b07
     ```
