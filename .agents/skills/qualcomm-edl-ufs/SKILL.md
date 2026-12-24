---
name: qualcomm-edl-ufs
description: >-
  Flash, rescue, and backup partitions on Realme GT Neo 2 (RMX3370, Qualcomm UFS)
  via QPST 2.7 (QSaharaServer.exe + fh_loader.exe) in EDL 9008 mode.
---

# Qualcomm EDL 9008 (UFS) Runbook — RMX3370

- **QPST Bin:** `C:\Program Files (x86)\Qualcomm\QPST\bin\` (`QSaharaServer.exe`, `fh_loader.exe`)
- **Programmer:** `C:\Users\phong\Documents\Antigravity\EDL\prog_firehose_ddr4_fwupdate.elf`
- **Polling Helper:** `C:\Users\phong\Documents\Antigravity\EDL\edl_dump_factory_standard.py` (`wait_for_9008(0.15)`)
- **RU Backup Dir (Current ROM):** `D:\EDL_Backup\dump_rmx3370_20261219_024811_RU\`
- **CN Backup Dir (Original ROM):** `D:\EDL_Backup\dump_rmx3370_20261122_154437_CN\`
- **Memory:** `--memoryname=ufs --sectorsizeinbytes=4096`

## Verified RMX3370 UFS Partition Sectors (4096-byte sectors)
| Partition | LUN | `start_sector` | `num_partition_sectors` | Size |
| :--- | :---: | :---: | :---: | :--- |
| `misc` | `0` | `8200` | `1` (BCB) | 4 KB (entry) |
| `boot` | `4` | `79366` | `24576` | 96 MB |
| `vbmeta_system` | `4` | `104250` | `16` | 64 KB |
| `vbmeta_vendor` | `4` | `104266` | `16` | 64 KB |
| `vbmeta` | `4` | `104282` | `16` | 64 KB |
| `dtbo` | `4` | `104298` | `6144` | 24 MB |
| `recovery` | `4` | `120218` | `32768` | 128 MB |

## Flash Single Partition (with auto-reboot)
1. Verify programmer & image exist and `image_size <= partition_size`; kill stale `QSaharaServer`/`fh_loader` processes.
2. Start 0.15s COM polling (`wait_for_9008(0.15)` for `VID_05C6&PID_9008`) BEFORE asking the user to enter EDL.
3. Upload programmer:
   `QSaharaServer.exe -p \\.\COM<X> -s 13:C:\Users\phong\Documents\Antigravity\EDL\prog_firehose_ddr4_fwupdate.elf`
4. Flash & reboot:
   `fh_loader.exe --port=\\.\COM<X> --memoryname=ufs --lun=<LUN> --start_sector=<START> --sectorsizeinbytes=4096 --sendimage=<file.img> --noprompt --showpercentagecomplete --zlpawarehost=1 --reset`

## Fast Boot Rescue (Bootloop / Bad Kernel — ~2–5s)
- Flash RU stock `lun4_boot.img` (or `rawprogram_boot_recovery_vbmeta.xml`) from `D:\EDL_Backup\dump_rmx3370_20261219_024811_RU` with `--reset`:
  `fh_loader.exe --port=\\.\COM<X> --memoryname=ufs --lun=4 --start_sector=79366 --sectorsizeinbytes=4096 --sendimage="D:\EDL_Backup\dump_rmx3370_20261219_024811_RU\lun4_boot.img" --noprompt --showpercentagecomplete --zlpawarehost=1 --reset`

## Flash Recovery (TWRP) & Boot Straight to Recovery
- **Lost DeepTest token constraint:** Hardware button combos (`Power + Vol Down`) CANNOT enter Fastboot/Recovery on this RMX3370. You can ONLY reach TWRP from booted Android OS (`adb reboot recovery`) or via EDL 9008 by flashing `misc` (`LUN 0`, `start_sector=8200`) with BCB `boot-recovery\0` + `--reset`.
- Realme UI runs `vendor_flash_recovery` during normal Android boot and silently overwrites custom recovery with stock before `adb reboot recovery` can run.
1. Confirm the device is unlocked (`Orange State`) and verify the image contains TWRP by decompressing its gzip ramdisk (`twres/`, `system/bin/twrp`).
2. Create a 4096-byte BCB file `misc_boot_recovery.bin` starting with ASCII `boot-recovery` (zero-padded).
3. Build a combined XML flashing both partitions in one `fh_loader.exe --sendxml=... --reset` pass:
   - `recovery`: `physical_partition_number="4"`, `start_sector="120218"`, `num_partition_sectors="32768"`
   - `misc`: `physical_partition_number="0"`, `start_sector="8200"`, `num_partition_sectors="1"`
4. On `--reset`, `abl` reads `misc` and boots directly into TWRP without entering Android.

## Full Firmware Restore (Preserves `userdata`)
- `fh_loader.exe --port=\\.\COM<X> --memoryname=ufs --search_path="D:\EDL_Backup\dump_rmx3370_20261219_024811_RU" --sendxml=rawprogram_firmware_all.xml,patch0.xml --noprompt --showpercentagecomplete --zlpawarehost=1 --reset`
- **QFIL GUI:** Always set `Configuration -> FireHose Configuration -> Device Type: ufs` and use `Flat Build`.
