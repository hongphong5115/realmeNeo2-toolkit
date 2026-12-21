# Hướng Dẫn Cấu Hình Đầy Đủ SuSFS (`v2.4.0` KPM) & `selinux_hide.kpm`

Tài liệu chi tiết toàn bộ các tùy chọn trong ứng dụng **SuSFS** (`org.susfs.manager`), CLI `ksu_susfs` và `selinux_hide.kpm` trên **Realme GT Neo 2 (`RMX3370RU`, Android 13, stock `boot.img` `4.19.157-perf+`, APatch + `nomount-v2.4.0.kpm`)**.

---

## Bảng Tóm Tắt Nhanh (Khuyến Nghị Chuẩn Cho Máy Stock + APatch)

| Mục trong App | Tùy chọn | Khuyến nghị | Ghi chú nhanh |
| :--- | :--- | :---: | :--- |
| **Basic Settings** | `Kernel Release` / `Kernel Version` | **`default`** | Đang dùng nhân stock Realme, không spoof để tránh *Tampered kernel*. |
| **Basic Settings** | `Execution Location` | **`Service`** | Mặc định an toàn cho `uname`. |
| **Basic Settings** | `Spoof Cmdline / Bootconfig` | **Để trống** | Chỉ dùng khi cần thay thế `/proc/cmdline` bằng file text riêng. |
| **Feature toggles** | `SuSFS Enable Log` | **TẮT** | Chỉ bật lúc debug; tắt giúp sạch `dmesg`. |
| **Feature toggles** | `Auto Start` | **BẬT** | Bắt buộc để tự chạy đủ 4 stage sau mỗi lần reboot. |
| **Feature toggles** | `Lock state` (`hide_bl_script`) | **BẬT** | Đặt lại prop `verifiedbootstate=green`, `vbmeta.device_state=locked`... |
| **Feature toggles** | `Cleanup Residue` | **TẮT** | Cẩn trọng: xóa hàng loạt thư mục module/tool rác, dễ xóa nhầm. |
| **Feature toggles** | `AVC Log Spoofing` | **BẬT** | Đổi `scontext`/`tcontext` root trong log AVC sang `u:r:kernel:s0`. |
| **Feature toggles** | `Hide SUS mounts for all processes` | **BẬT** | Ẩn 2 mount `zygisk_vector/bin/dex2oat{32,64}` trên cả 3 file mount; chỉ bật ở `service` nên không cản Zygisk. |
| **Feature toggles** | `Hide SELinux modifications` | **BẬT** | Kích hoạt `selinux_hide.kpm` (7 hook: Netlink `fsetxattr`, `sockcreate`, `fscreate`, `/sys/fs/selinux/policy`, `policyload`). |
| **Feature toggles** | `Exclude list only` | **TẮT** | Tắt = bảo vệ toàn bộ app thường không có quyền root (`non_su`). |
| **SUS Paths** | 11 đường dẫn Soter | **GIỮ NGUYÊN** | Phối hợp với `nomount` + `soter_remover` để ẩn sạch Soter. |
| **SUS path UID filter** | Danh sách app **được phép thấy** | **ĐỂ TRỐNG** | Là **ALLOWLIST**: để trống = ẩn với mọi app thường. |
| **SUS Loop Paths** | Đường dẫn tự gắn cờ file mới | **ĐỂ TRỐNG** | Chỉ thêm thư mục/file hay bị tạo mới (VD: `/sdcard/Android/data/...`). |
| **SUS Maps** | Ẩn VMA file-backed | **ĐỂ TRỐNG** | Chỉ thêm khi có file `.so`/`.bin` cụ thể bị lộ trong `/proc/self/maps`. |
| **Kstat Configuration** | Giả mạo `stat`/`statx` | **ĐỂ TRỐNG** | Chỉ dùng khi bind-mount/đè file hệ thống cần giữ `ino`/`mtime` gốc. |
| **Priority UID filter** | Ẩn truy vấn priority/ioprio | **GIỮ 4 APP** | `me.bmax.apatch`, `luckytool`, `revancedxposed`, `hma_oss`. |
| **APatch Manager** | `Hide SELinux modification` | **BẬT** | Chạy song song không xung đột với `selinux_hide.kpm`. |

---

## Mục 1 — `Basic Settings` (Cài đặt cơ bản)

### 1.1. `Kernel Release` & `Kernel Version` (Spoof `uname`)
- **Chức năng:** Giả mạo chuỗi release (VD: `4.19.157-perf+`) và version/build time (VD: `#1 SMP PREEMPT ...`) đồng bộ trên cả **3 kênh**:
  1. Syscall `uname(2)` (`__arm64_sys_newuname`)
  2. `/proc/version` (`version_proc_show`, giữ nguyên phần compiler banner gốc của Realme)
  3. `/proc/sys/kernel/osrelease` và `/proc/sys/kernel/version` (`proc_do_uts_string`)
- **Nên bật hay tắt?**
  - **Để `default` cả 2 ô** nếu bạn dùng **stock `boot.img`**. Nhân gốc Realme đã khớp chuẩn chữ ký hệ thống; đổi sang chuỗi lạ có thể làm detector báo *Tampered / spoofed kernel*.
  - **Chỉ điền giá trị custom** khi bạn flash custom kernel có tên lạ (VD: `-dirty`, `-SukiSU`) và muốn giả lập lại chuỗi stock `4.19.157-perf+`.

### 1.2. `Execution Location` (`Service` / `Post-FS-Data`)
- **Chức năng:** Chọn thời điểm áp dụng `set_uname` khi khởi động lại (`post-fs-data` chạy sớm trước khi Zygote/app khởi động; `service` chạy ở giai đoạn `late_start`).
- **Nên chọn:**
  - **`Service`** (mặc định) khi giữ `default`.
  - **`Post-FS-Data`** nếu bạn **có spoof `uname`** (giúp ẩn chuỗi nhân trước khi các dịch vụ hệ thống khởi chạy và tránh cảnh báo độ nhất quán thời điểm spoof).

### 1.3. `Apply`
- Lưu cấu hình tab Basic Settings và áp trực tiếp xuống `SuSFS.kpm` ngay lập tức.

### 1.4. `Slot Information`
- **Chức năng:** Hiển thị thông tin slot boot hiện tại (`non-ab` trên RMX3370) cùng giá trị `uname` / build time đang chạy; có nút `Use Uname` / `Use Build Time` để điền nhanh vào ô nhập.
- **Lưu ý:** Chỉ dùng để tham khảo/copy nhanh.

### 1.5. `Spoof Cmdline / Bootconfig`
- **Chức năng:** Chọn 1 file văn bản để `SuSFS.kpm` trả về thay cho `/proc/cmdline` thật khi app thường đọc (root vẫn đọc `/proc/cmdline` gốc).
- **Nên bật hay tắt?**
  - **Để trống** nếu máy đã sạch các cờ bootloader trên `/proc/cmdline` hoặc không có app nào soi trực tiếp `/proc/cmdline`.
  - **Chỉ dùng** khi 1 detector cụ thể đọc trực tiếp `/proc/cmdline` và báo cờ `androidboot.verifiedbootstate=orange` / `flash.locked=0`: lúc đó hãy dump `/proc/cmdline` gốc ra 1 file trong `/data/adb/`, chỉ sửa đúng mấy cờ đó thành `green` / `locked` / `1` rồi chọn file đó (giữ nguyên toàn bộ tham số khác của máy).

### 1.6. `Backup` / `Restore` & `Confirm Reset`
- **`Backup`:** Xuất toàn bộ cấu hình SuSFS (paths, filters, toggles, kstat...) ra file `.susfs_backup` (JSON) để lưu dự phòng. **Nên backup 1 bản ngay sau khi thiết lập ổn định.**
- **`Restore`:** Khôi phục từ file backup JSON (hoặc file cấu hình SukiSU-Nova `FSUS v1` thông qua `ksu_susfs dump_fsus`). Sẽ ghi đè cấu hình hiện tại.
- **`Confirm Reset`:** Đặt toàn bộ cấu hình SuSFS về mặc định ban đầu (xóa hết các path, filter, kstat đã lưu).

---

## Mục 2 — `Feature toggles` (Các công tắc tính năng)

> **Lưu ý trong app:** Các công tắc hiển thị **trạng thái cấu hình đã lưu**, không tự thăm dò ngược trạng thái tạm thời trong nhân nếu bạn thay đổi bằng tay qua terminal.

### 2.1. `SuSFS Enable Log` (`enable_log`)
- **Chức năng:** Bật/tắt việc `SuSFS.kpm` in log hoạt động (`susfs_kpm: ...`) vào kernel ring buffer (`dmesg`).
- **Khuyến nghị: TẮT.**
- **Lý do:** Tắt giúp `dmesg` sạch, tránh rò chuỗi `susfs_kpm` và giảm ghi log không cần thiết. Chỉ bật tạm khi cần gỡ lỗi.

### 2.2. `Auto Start` (`auto_start_enabled`)
- **Chức năng:** Cho phép module `susfs4ksu` tự động nạp cấu hình qua 4 giai đoạn boot:
  1. `post-fs-data`: bật `selinux_hide`, `uid_mode`, `avc_spoof`, `cmdline`, `add_sus_kstat` (chưa bật `hide_sus_mnts` để Zygisk mount bình thường).
  2. `post-mount`: chạy `update_sus_kstat` nếu có đường dẫn kstat động.
  3. `service`: bật `hide_sus_mnts_for_non_su_procs`, nạp `sus_paths`, `sus_loop_paths`, `sus_maps`, `kstat_configs`, `sus_path_uid_filter`, `priority_uid_filter`.
  4. `boot-completed`: áp lại bộ lọc UID / loop paths và chạy `hide_bl_script` / `cleanup_residue` nếu được bật.
- **Khuyến nghị: BẬT.** *(Yêu cầu đã embed `SuSFS.kpm` và `selinux_hide.kpm` vào `boot.img` để có hiệu lực ngay từ lúc khởi động.)*

### 2.3. `Lock state` (`enable_hide_bl` / `hide_bl_script`)
- **Chức năng:** Chạy script chuẩn Shamiko ở giai đoạn `boot-completed` dùng `resetprop` đặt lại các thuộc tính bootloader/verified boot về trạng thái máy khóa gốc (`ro.boot.verifiedbootstate=green`, `ro.boot.vbmeta.device_state=locked`, `ro.boot.flash.locked=1`, `ro.boot.realmebootstate=green`, `ro.boot.realme.lockstate=1`, `ro.debuggable=0`, `ro.secure=1`...).
- **Khuyến nghị: BẬT.**
- **Lưu ý:** Nếu bạn đã có module khác chỉnh cùng bộ prop này (như PIF Inject / Shamiko), script có cơ chế kiểm tra giá trị hiện có trước khi ghi để hạn chế đụng độ.

### 2.4. `Cleanup Residue` (`enable_cleanup_residue`)
- **Chức năng:** Tự động `rm -rf` một danh sách ~34 thư mục/file tồn dư của các module/tool hay bị detector quét (như `/data/local/tmp/resetprop`, `/data/local/stryker/`, `/data/local/tmp/HyperCeiler`, `/storage/emulated/0/Download/advanced/`...).
- **Khuyến nghị: TẮT.**
- **Lý do:** Có rủi ro xóa nhầm dữ liệu nếu bạn đang dùng một trong các công cụ/thư mục đó. Chỉ bật khi bạn thật sự biết rõ máy có tồn dư cũ và đã kiểm tra danh sách trong `modules/susfs4ksu/bin/susfs_ctl`.

### 2.5. `AVC Log Spoofing` (`enable_avc_log_spoofing`)
- **Chức năng:** Hook `avc_audit_post_callback` để tự động đổi cả `scontext` (`ssid`) và `tcontext` (`tsid`) trong dòng log SELinux `avc: denied` từ các domain root/framework (`:su:`, `:magisk:`, `:magisk_file:`, `:apatch:`, `:ksu:`, `:ksu_file:`, `:xposed_data:`, `:xposed_file:`, `:lsposed_file:`, `:zygisk:`, `:zygisk_file:`) sang `u:r:kernel:s0` (và khôi phục SID gốc ngay sau khi in log).
- **Khuyến nghị: BẬT.**
- **Lý do:** Chi phí CPU gần bằng 0, không làm đổi quyền SELinux thực tế, nhưng đảm bảo log `dmesg`/`logcat` không bao giờ lộ tên context root nếu phát sinh từ chối quyền.

### 2.6. `Hide SUS mounts for all processes` (`hide_sus_mounts_for_all_procs`)
- **Chức năng:** Ẩn các điểm mount đáng ngờ trong cả 3 file `/proc/pid/mounts`, `/proc/pid/mountinfo`, `/proc/pid/mountstats` (hook `show_vfsmnt`, `show_mountinfo`, `show_vfsstat`). Kiểm tra đầy đủ:
  - `mnt_id >= 100000`
  - `devname` (`KSU`, `APatch`, `magisk`, `/data/adb`, `/debug_ramdisk`, `susfs`)
  - Chuỗi `vfsmnt->mnt_root` và `mnt_mountpoint` (bắt trọn các bind-mount từ `/data/adb/modules/...` như `zygisk_vector/bin/dex2oat32` & `dex2oat64`)
  - Giữ nguyên `mnt_id` tự nhiên của Android stock, **0 xung đột với `nomount-v2.4.0.kpm`**.
- **Khuyến nghị: BẬT.**
- **Lý do:** Đã chứng minh trực tiếp trên máy `7ca5ca91` đưa số mount rò `zygisk_vector/dex2oat` của app từ `2 → 0` trên cả 3 file, đồng thời vẫn để Zygisk mount sạch ở `post-fs-data` trước khi bật lọc ở `service`.

### 2.7. `Hide SELinux modifications` (`enable_selinux_hide`)
- **Chức năng:** Bật/tắt module độc lập **`selinux_hide.kpm`** (`author=APatch Modules Team`, 7 hook không trùng APatch):
  - `security_context_to_sid`, `security_context_to_sid_force`, `security_context_to_sid_default`
  - `security_setprocattr` (chặn `sockcreate`, `fscreate`, `exec`, `keycreate`, `current`)
  - `selinux_inode_setxattr` (chặn Netlink socket `fsetxattr` relabel probe)
  - `selinux_status_update_policyload` (đóng băng bộ đếm `policyload`)
  - `security_read_policy` (chặn app thường đọc raw binary `/sys/fs/selinux/policy` bằng `-EACCES`)
  - Trả về `-EINVAL (22)` giống nhân sạch chưa từng có các type `magisk`, `magisk_file`, `xposed_data`, `xposed_file`, `lsposed_file`, `ksu`, `ksu_file`, `adbroot`, `su`, `apatch`, `zygisk`, `zygisk_file` (cùng tối đa 32 token động thêm qua CLI).
- **Khuyến nghị: BẬT** (và giữ **BẬT** luôn tùy chọn *Hide SELinux modification* trong APatch Manager — hai lớp bổ trợ nhau, không xung đột).

### 2.8. `Exclude list only` (`apatch_uid_mode`)
- **Chức năng:** Chọn phạm vi app chịu tác động của toàn bộ quy tắc ẩn trong `SuSFS.kpm`:
  - **TẮT (`non_su`, khuyến nghị):** Áp dụng ẩn cho **mọi app không được cấp root** (`UID 10000..19999` và tiến trình `isolated 90000..99999`).
  - **BẬT (`exclude`):** Chỉ áp dụng ẩn cho các app bạn đã tick **Exclude Modifications** trong APatch Manager (và tiến trình isolated).
- **Khuyến nghị: TẮT (`non_su`).**
- **Lý do:** App ngân hàng, ví điện tử, detector mới cài sẽ được bảo vệ ngay lập tức mà không cần nhớ vào APatch Manager tick từng app; các app quản lý đã cấp quyền Superuser (`APatch`, `SuSFS`, `Termux`...) vẫn tự động nhìn thấy bình thường.

---

## Mục 3 — `SUS Paths` (Ẩn tệp và thư mục ở tầng VFS sâu)

- **Chức năng:** Ẩn hoàn toàn tệp/thư mục với app thường qua chuỗi hook VFS sâu: `do_sys_open`, `vfs_statx`, `faccessat`, `readlinkat`, `inode_permission` + `inode_permission2` (chặn cả mở đường dẫn tương đối `chdir + open` / `openat(dirfd, ...)`), `filldir*` (ẩn khỏi `ls`/`readdir`), `__arm64_sys_inotify_add_watch` và `inotify_show_fdinfo` (ẩn khỏi `/proc/self/fdinfo`).
- **2 nhóm nút thêm:**
  - `Add App Path`: chọn nhanh ứng dụng để tự điền `/sdcard/Android/data/<pkg>` hoặc `/sdcard/Android/obb/<pkg>`.
  - `Other` (`Add SUS Path`): nhập đường dẫn tuyệt đối bất kỳ.
- **Khuyến nghị cấu hình:**
  - **Giữ nguyên 11 đường dẫn Soter** đã nạp sẵn:
    - `/vendor/lib/vendor.qti.hardware.soter@1.0.so`
    - `/vendor/lib64/vendor.qti.hardware.soter@1.0.so`
    - `/vendor/firmware_mnt/image/soter64.mdt` và `soter64.b00` → `soter64.b07`
  - **Không thêm bừa bãi** các thư mục hệ thống lớn (`/system`, `/vendor`, `/data/adb` nếu không cần) vì có thể làm chậm VFS hoặc gây lỗi app phụ thuộc.

---

## Mục 4 — `SUS path UID filter` (Bộ lọc cho phép thấy SUS Paths)

> **Cảnh báo dễ nhầm lẫn:** Theo đúng chuẩn Simonpunk SuSFS `v2.4.0`, đây là **ALLOWLIST (danh sách NGOẠI LỆ được phép nhìn thấy)**, **KHÔNG PHẢI** danh sách app bị ẩn!

- **Cơ chế hoạt động:**
  - **Để trống (0 app được chọn):** Mọi đường dẫn trong `SUS Paths` sẽ bị **ẩn khỏi TẤT CẢ các app thường**.
  - **Chọn app A, B:** **CHỈ app A và B được phép nhìn thấy** các đường dẫn trong `SUS Paths`; mọi app khác vẫn nhận `ENOENT` (không tồn tại).
- **Khuyến nghị: ĐỂ TRỐNG.**
- **Khi nào mới dùng?** Chỉ khi bạn ẩn 1 đường dẫn chung (VD: dữ liệu một app cụ thể hoặc thư mục mod) nhưng vẫn muốn 1 app đồng hành (không có root) đọc được đường dẫn đó.

---

## Mục 5 — `SUS Loop Paths` (Ẩn đường dẫn có tệp sinh mới động)

- **Chức năng:** Tương tự `SUS Paths`, nhưng được bổ sung hook **`d_instantiate` + `d_instantiate_new`** (F2FS/ext4) để **tự động đóng dấu `AS_FLAGS_SUS_PATH` ngay tại thời điểm nhân tạo tệp mới** dưới đường dẫn đã đăng ký (kể cả đường dẫn chưa tồn tại tại lúc cấu hình, không cần chạy `apply` lại), đồng thời áp lại ở `boot-completed`.
- **Khuyến nghị: ĐỂ TRỐNG** nếu chưa có nhu cầu đặc biệt.
- **Khi nào nên dùng?**
  - Cần ẩn thư mục app trong `/sdcard/Android/data/<pkg>` hoặc `/data/local/tmp/...` nơi file bị xóa đi tạo lại liên tục (inode thay đổi).
  - *Lưu ý:* Không hỗ trợ phân vùng thẻ nhớ gắn ngoài `/storage/XXXX-XXXX`.

---

## Mục 6 — `SUS Maps` (Ẩn ánh xạ bộ nhớ file-backed)

- **Chức năng:** Ẩn mọi VMA ánh xạ từ một tệp `.so` / `.dex` / `.bin` cụ thể trên **đủ 6/6 kênh** của `/proc/self/`:
  1. `/proc/self/maps` (`show_map_vma`)
  2. `/proc/self/smaps` (`show_smap`)
  3. `/proc/self/smaps_rollup` (`smaps_pte_range`, trừ đúng RSS/PSS của trang bị ẩn)
  4. `/proc/self/map_files` (`proc_map_files_readdir` + `proc_map_files_lookup` + `proc_map_files_instantiate`)
  5. `/proc/self/pagemap` (`pagemap_read`, trả `0x0`, không giữ `mmap_sem` khi copy sang user)
  6. `/proc/self/mem` (`mem_rw`, trả `-EIO`)
- **Giới hạn cần biết:** Chỉ ẩn VMA gắn với **tệp thực trên ổ đĩa**; không ẩn vùng bộ nhớ ẩn danh (`anonymous mmap` không có file) và không che được mã máy bị patch trực tiếp (inline hook/PLT hook).
- **Khuyến nghị: ĐỂ TRỐNG.** Chỉ thêm đường dẫn tuyệt đối của tệp `.so` cụ thể nếu một detector báo đích danh tên thư viện đó bị lộ trong `/proc/self/maps`.

---

## Mục 7 — `Kstat Configuration` (Giả mạo thông tin `stat` / `statx`)

- **Chức năng:** Hook `vfs_getattr_nosec` để trả về thông tin siêu dữ liệu tệp giả (inode, dev, nlink, size, atime/mtime/ctime, blocks, blksize) cho app thường.
- **4 thao tác chuẩn trong tab này:**
  1. **`Add Kstat Path` (`add_sus_kstat`):** Chụp lại toàn bộ `stat` gốc của tệp **trước khi** tệp bị thay thế/bind-mount.
  2. **`Update` (`update_sus_kstat`):** Cập nhật sang inode mới sau khi thay tệp, **giữ `ino`/`dev`/`mtime`/`ctime` gốc** nhưng **hiện `size` và `blocks` thực tế của tệp mới** (tránh lỗi các app kiểm tra kích thước file khớp với nội dung đọc được).
  3. **`Update Full Clone` (`update_sus_kstat_full_clone`):** Cập nhật sang inode mới và **giữ nguyên cả 12 trường gốc (bao gồm cả `size` và `blocks` cũ)**.
  4. **`Add Kstat Static Configuration` (`add_sus_kstat_statically`):** Nhập thủ công từng trường (`Identity`, `Timestamps`, `Storage`); ô nào để `default` thì giữ giá trị thật của kernel.
- **Khuyến nghị: ĐỂ TRỐNG.** Bạn đang dùng **`nomount-v2.4.0.kpm`** (chuyển hướng VFS sạch không bind-mount) nên không cần tạo kstat giả thủ công trừ khi bạn tự bind-mount đè 1 file hệ thống có kiểm tra `ino`/`mtime`.

---

## Mục 8 — `Priority UID filter` (Ẩn truy vấn độ ưu tiên tiến trình)

- **Chức năng:** Chặn các app khác dùng syscall `getpriority` / `setpriority` / `ioprio_get` / `ioprio_set` để dò sự tồn tại của các gói ứng dụng nhạy cảm (UID `10000..19999`) thông qua việc xem một UID có đang hoạt động hay không.
- **Khuyến nghị: GIỮ BẬT với các app nhạy cảm (hiện có 4 app):**
  - `me.bmax.apatch` (APatch Manager)
  - `com.luckyzyx.luckytool` (LuckyTool)
  - `io.github.chsbuffer.revancedxposed` (ReVanced Xposed)
  - `org.frknkrc44.hma_oss` (Hide My Applist)
  - *(Nếu sau này cài thêm app quản lý root/LSPosed/detector có UI độc lập, hãy thêm vào danh sách này rồi bấm lưu.)*

---

## Mục 9 — `Enabled Features Status` (Trạng thái runtime)

- **Chức năng:** Chỉ đọc (read-only), truy vấn trực tiếp từ nhân qua `susfs_ctl status` và `ksu_susfs show enabled_features`:
  - `Version`: `v2.4.0`
  - `Kernel variant`: `NON-GKI`
  - `Implementation`: `KPM`
  - Danh sách **10/10 cờ `CONFIG_KSU_SUSFS_*`** đang hoạt động trong `SuSFS.kpm`.
- **Cách dùng:** Bấm nút **Refresh** (góc trên bên phải) sau khi nạp KPM hoặc sau khi reboot để xác nhận `SuSFS.kpm` và `selinux_hide.kpm` đều đang online.

---

## Mục 10 — Tùy Chọn Nâng Cao Qua CLI (`ksu_susfs`) & Quy Tắc Phối Hợp An Toàn

### 10.1. `open_redirect` mức inode (chỉ qua CLI `ksu_susfs`)
- Đổi hướng lời mở tệp cho cả đường dẫn tuyệt đối, đường dẫn tương đối (`openat(dirfd, "rel")`) và symlink (`do_filp_open`):
  ```sh
  /data/adb/ap/bin/ksu_susfs add_open_redirect <file_goc> <file_thay_the> <uid_scheme>
  ```
- Giá trị `<uid_scheme>`:
  - `0`: Tiến trình không phải app (`app_id < 10000`, gồm root/system)
  - `1`: Chỉ tiến trình root (`uid == 0`)
  - `2`: Mọi tiến trình không có quyền SU (`NON_SU_PROC`, **khuyên dùng cho app**)
  - `3` / `4`: App mục tiêu chuẩn của SuSFS (`sus_is_target_app()`)

### 10.2. Thêm/xóa context SELinux động lúc runtime (`selinux_hide.kpm`)
- Ngoài 12 context mặc định, nếu phát hiện detector kiểm tra một type SELinux mới:
  ```sh
  # Xem trạng thái và số lần đã chặn
  /data/adb/ap/bin/ksu_susfs selinux_hide status

  # Thêm token mới (tối đa 32 token, có hiệu lực ngay lập tức)
  /data/adb/ap/bin/ksu_susfs selinux_hide add ":ten_type_moi:"

  # Xóa toàn bộ token thêm thủ công (12 context mặc định vẫn giữ nguyên)
  /data/adb/ap/bin/ksu_susfs selinux_hide clear
  ```

### 10.3. Quy tắc vàng khi phối hợp với APatch & `nomount-v2.4.0.kpm`
1. **APatch `Hide SELinux modification` = BẬT** + **SuSFS `Hide SELinux modifications` = BẬT:** Đây là cặp chạy song song đã xác minh 0 xung đột. **Không** cài thêm `Admirepowered/selinux_hook` khi vẫn đang bật *Hide SELinux modification* của APatch (sẽ đụng 5 hàm inline hook).
2. **Không dùng lệnh `su <app_uid>` (như `su 10098`) để ghi trực tiếp vào `/sys/fs/selinux/context` hoặc `/proc/self/attr/current`:** Do lỗi upstream của APatch `kpimg` trên 4.19 (`BUG_ON(!sattr)` khi `uid >= 10000` nhưng vẫn mang context `u:r:magisk:s0`). App thường chạy ở `u:r:untrusted_app:s0` không bao giờ gặp lỗi này.
3. **Không dùng `SUS Paths` để ẩn trùng các đường dẫn redirect của `nomount`:** Đường dẫn nào cần *đổi nội dung file* (như `manifest.xml` của `soter_remover`) để `nomount` lo; đường dẫn nào cần *biến mất hoàn toàn* (`ENOENT`) ở tầng VFS sâu thì dùng `SUS Paths` (như 11 file Soter).
