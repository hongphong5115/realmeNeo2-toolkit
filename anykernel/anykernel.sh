### AnyKernel3 Ramdisk Mod Script
## osm0sis @ xda-developers

### AnyKernel setup
# global properties
properties() { '
kernel.string=Realme GT Neo 2 RUI4 SukiSU-Nova + SUSFS v2.4.0 + NoMount v2.4.0 + KPM + Auto-AVB2
do.devicecheck=0
do.modules=0
do.systemless=0
do.cleanup=1
do.cleanuponabort=0
supported.versions=
supported.patchlevels=
supported.vendorpatchlevels=
'; } # end properties

# boot shell variables
BLOCK=/dev/block/bootdevice/by-name/boot;
IS_SLOT_DEVICE=0;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;

# import functions/variables and setup patching - see for reference (DO NOT REMOVE)
. tools/ak3-core.sh;

# Auto-disable AVB 2.0 verification (flags |= 0x02) on vbmeta* before flashing boot
disable_avb2_vbmeta() {
  local part dev dir cand hdr magic cur new verify patched_list;
  patched_list=" ";
  hdr="$AKHOME/vbmeta_hdr.bin";
  ui_print " " "Checking AVB 2.0 (vbmeta) status...";

  for part in vbmeta vbmeta_system vbmeta_vendor; do
    dev="";
    for dir in /dev/block/bootdevice/by-name /dev/block/by-name; do
      for cand in "$part$SLOT" "$part"; do
        if [ -e "$dir/$cand" ]; then
          dev="$dir/$cand";
          break 2;
        fi;
      done;
    done;
    [ -n "$dev" ] || continue;

    case "$patched_list" in
      *" $dev "*) continue ;;
    esac;
    patched_list="$patched_list$dev ";

    rm -f "$hdr" "$hdr.new";
    dd if="$dev" of="$hdr" bs=4096 count=1 2>/dev/null || continue;
    [ "$(wc -c < "$hdr" 2>/dev/null | tr -d ' \n\r\t')" = "4096" ] || continue;

    magic=$(dd if="$hdr" bs=1 count=4 2>/dev/null | od -An -tx1 | tr -d ' \n\r\t');
    if [ "$magic" != "41564230" ]; then
      ui_print " - $part: skipped (not AVB0 header)";
      continue;
    fi;

    cur=$(dd if="$hdr" bs=1 skip=123 count=1 2>/dev/null | od -An -tu1 | tr -d ' \n\r\t');
    [ -n "$cur" ] || continue;

    if [ $((cur & 2)) -ne 0 ]; then
      ui_print " - $part: AVB 2.0 already disabled (flags=0x0$cur)";
      continue;
    fi;

    new=$((cur | 2));
    dd if="$hdr" of="$hdr.new" bs=1 count=123 2>/dev/null || continue;
    printf "\\$(printf '%03o' "$new")" >> "$hdr.new";
    dd if="$hdr" bs=1 skip=124 count=3972 2>/dev/null >> "$hdr.new" || continue;

    if [ "$(wc -c < "$hdr.new" 2>/dev/null | tr -d ' \n\r\t')" != "4096" ]; then
      ui_print " - $part: skipped (header build size mismatch)";
      continue;
    fi;

    dd if="$hdr.new" of="$dev" bs=4096 count=1 conv=notrunc 2>/dev/null || {
      ui_print " - $part: warning - write failed";
      continue;
    };
    sync;

    verify=$(dd if="$dev" bs=1 skip=123 count=1 2>/dev/null | od -An -tu1 | tr -d ' \n\r\t');
    if [ "$verify" = "$new" ]; then
      ui_print " - $part: disabled AVB 2.0 (0x0$cur -> 0x0$verify)";
    else
      ui_print " - $part: warning - verify mismatch (got $verify)";
    fi;
  done;

  rm -f "$hdr" "$hdr.new";
}

disable_avb2_vbmeta;

# boot install
dump_boot;

write_boot;
## end boot install
