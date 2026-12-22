#!/bin/sh
# test.sh PREFIX WORKDIR: boot the GRUB that build.sh installed under PREFIX,
# x86_64-efi under qemu + OVMF and i386-pc from an El Torito CD under
# qemu-system-i386 (SeaBIOS), each running the same script from a memdisk:
# ext2, FAT and iso9660 images on loopback (ls, cat), md5/sha1/sha512/crc32,
# gzio and xzio against the plain file, cmp both ways, hexdump, regexp with
# two groups, echo -e. Each platform's serial output must equal
# boot.expected, which is the gcc-built GRUB 2.14's output for the same
# memdisk. A platform PREFIX lacks is skipped. Exit status 0 only if every
# platform booted matched.
#
# Needs qemu-system-x86_64 with OVMF (/usr/share/OVMF), qemu-system-i386,
# mke2fs, mkfs.fat, mcopy, xorriso, gzip and xz on the host. The images'
# metadata is fixed (UUIDs, labels, time) so the run is repeatable.
set -u
T=$(cd "$(dirname "$0")" && pwd)
P=${1:?usage: test.sh PREFIX WORKDIR}
W=${2:?usage: test.sh PREFIX WORKDIR}
MK=$P/bin/grub-mkimage
[ -x "$MK" ] || { echo "test.sh: no $MK"; exit 1; }
mkdir -p "$W/md/root/sub" "$W/md/fatroot" "$W/md/isoroot"
M=$W/md
echo "hello from a memdisk" > "$M/hello.txt"
echo "hello from a memdisk" > "$M/root/hello.txt"
seq 1 400 > "$M/root/sub/numbers.txt"
seq 1000 1300 > "$M/root/z.txt"
echo "fat file" > "$M/fatroot/F.TXT"
echo "iso file" > "$M/isoroot/iso.txt"
seq 1000 1300 > "$M/z.txt"
gzip -9 -n -c "$M/z.txt" > "$M/z.txt.gz"
xz --check=crc32 -c "$M/z.txt" > "$M/z.txt.xz"
rm -f "$M/e2.img" "$M/fat.img" "$M/i.iso"
E2FSPROGS_FAKE_TIME=1700000000 mke2fs -q -t ext2 -b 1024 -U 11111111-2222-3333-4444-555555555555 \
  -E hash_seed=11111111-2222-3333-4444-555555555555 -L PXXE2 -d "$M/root" "$M/e2.img" 512 || exit 1
mkfs.fat -C -i 12345678 -n PXXFAT "$M/fat.img" 256 > /dev/null || exit 1
MTOOLS_SKIP_CHECK=1 mcopy -m -i "$M/fat.img" "$M/fatroot/F.TXT" ::F.TXT || exit 1
SOURCE_DATE_EPOCH=1700000000 xorriso -as mkisofs -quiet -V PXXISO -o "$M/i.iso" "$M/isoroot" || exit 1
printf '%s\n' \
  'echo PXXGRUB-WIDE' \
  'loopback e (memdisk)/e2.img' \
  'ls (e)/' \
  'ls (e)/sub/' \
  'cat (e)/hello.txt' \
  'hashsum --hash md5 (e)/sub/numbers.txt' \
  'hashsum --hash sha1 (e)/sub/numbers.txt' \
  'hashsum --hash sha512 (e)/sub/numbers.txt' \
  'hashsum --hash crc32 (e)/sub/numbers.txt' \
  'if cmp (memdisk)/hello.txt (e)/hello.txt; then echo PXXGRUB-CMP-SAME; else echo PXXGRUB-CMP-DIFF; fi' \
  'loopback f (memdisk)/fat.img' \
  'ls (f)/' \
  'cat (f)/F.TXT' \
  'loopback i (memdisk)/i.iso' \
  'ls (i)/' \
  'cat (i)/iso.txt' \
  'echo PXXGRUB-GZ' \
  'if cmp (memdisk)/z.txt.gz (e)/z.txt; then echo PXXGRUB-GZ-SAME; else echo PXXGRUB-GZ-DIFF; fi' \
  'echo PXXGRUB-XZ' \
  'if cmp (memdisk)/z.txt.xz (e)/z.txt; then echo PXXGRUB-XZ-SAME; else echo PXXGRUB-XZ-DIFF; fi' \
  'echo PXXGRUB-CMP-NEG' \
  'if cmp (memdisk)/hello.txt (e)/z.txt; then echo PXXGRUB-NEG-SAME; else echo PXXGRUB-NEG-DIFF; fi' \
  'hexdump (memdisk)/hello.txt' \
  "regexp --set=1:a --set=2:b '^([a-z]+)-([a-z0-9]+)' 'grub-efi64'" \
  'echo PXXGRUB-RE2 $a $b' \
  "echo -e 'tab\\there'" \
  'echo PXXGRUB-DONE' \
  'halt' > "$M/grub.cfg"
tar -C "$M" --mtime=@1700000000 --owner=0 --group=0 -cf "$M/memdisk.tar" \
  hello.txt grub.cfg e2.img fat.img i.iso z.txt.gz z.txt.xz
printf '%s\n' 'serial --unit=0 --speed=115200' 'terminal_output serial' \
  'terminal_input serial' 'echo PXXGRUB-START' 'configfile (memdisk)/grub.cfg' > "$W/embed.cfg"
# every module the script needs goes into the core image: there is no
# module directory to load from
MODS="serial terminal echo halt test regexp cat normal configfile ls hashsum memdisk tar
  gcry_sha256 gcry_md5 gcry_sha1 gcry_sha512 gcry_crc loopback ext2 fat iso9660 gzio xzio hexdump cmp"
clean() { tr -d '\r' | sed 's/\x1b\[[0-9;?]*[A-Za-z]//g' | grep -av '^ *$' | grep -a -A200 PXXGRUB-START; }
fails=0 ran=0

check() {   # check PLATFORM: compare $W/PLATFORM.out with boot.expected
  ran=$((ran + 1))
  if cmp -s "$W/$1.out" "$T/boot.expected"; then echo "test.sh: $1: PASS"
  else echo "test.sh: $1: FAIL"; diff "$T/boot.expected" "$W/$1.out" | head -10; fails=$((fails + 1)); fi
}

if [ -d "$P/lib/grub/x86_64-efi" ]; then
  mkdir -p "$W/esp/EFI/BOOT"
  # shellcheck disable=SC2086
  "$MK" -O x86_64-efi -d "$P/lib/grub/x86_64-efi" -o "$W/esp/EFI/BOOT/BOOTX64.EFI" \
    -c "$W/embed.cfg" -m "$M/memdisk.tar" -p '(memdisk)' $MODS > "$W/mkimage-efi.log" 2>&1 \
    || { echo "test.sh: x86_64-efi: grub-mkimage failed"; tail -3 "$W/mkimage-efi.log"; exit 1; }
  cp /usr/share/OVMF/OVMF_VARS_4M.fd "$W/vars.fd"
  : > "$W/efi.serial"
  timeout 120 qemu-system-x86_64 -machine q35 -m 256 -display none -no-reboot \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
    -drive if=pflash,format=raw,file="$W/vars.fd" \
    -drive format=raw,file=fat:rw:"$W/esp" -serial file:"$W/efi.serial" > "$W/qemu-efi.log" 2>&1
  clean < "$W/efi.serial" > "$W/x86_64-efi.out"
  check x86_64-efi
fi
if [ -d "$P/lib/grub/i386-pc" ]; then
  mkdir -p "$W/iso/boot"
  # shellcheck disable=SC2086
  "$MK" -O i386-pc-eltorito -d "$P/lib/grub/i386-pc" -o "$W/iso/boot/core.img" \
    -c "$W/embed.cfg" -m "$M/memdisk.tar" -p '(memdisk)' biosdisk $MODS > "$W/mkimage-pc.log" 2>&1 \
    || { echo "test.sh: i386-pc: grub-mkimage failed"; tail -3 "$W/mkimage-pc.log"; exit 1; }
  xorriso -as mkisofs -quiet -R -b boot/core.img -no-emul-boot -boot-load-size 4 \
    -boot-info-table -o "$W/cd.iso" "$W/iso" > "$W/xorriso.log" 2>&1 || { echo "test.sh: xorriso failed"; exit 1; }
  : > "$W/pc.serial"
  timeout 120 qemu-system-i386 -m 256 -display none -no-reboot \
    -cdrom "$W/cd.iso" -boot d -serial file:"$W/pc.serial" > "$W/qemu-pc.log" 2>&1
  clean < "$W/pc.serial" > "$W/i386-pc.out"
  check i386-pc
fi
[ "$ran" -gt 0 ] || { echo "test.sh: no platform under $P/lib/grub"; exit 1; }
[ "$fails" -eq 0 ]
