#!/bin/bash
# allpxx.sh: Linux 6.18, the disk configuration (tinyconfig + virtio disk,
# ext2, a shell), built from nothing with pxx doing every compile, every
# assembly and every link of the image, then booted in QEMU.
#
#   make CC=kcc.py LD=bin/ld (nld, tools/nodisx/ld/ld.c compiled by pxx)
#
# kcc.py does each C file (the 16-bit setup with -m16), each .S, the linker
# scripts and asm-offsets/bounds by pxx, and gives gcc only Kconfig's and
# kbuild's compiler probes (logged). The `as` and `ld` first on gcc's path
# (COMPILER_PATH) log each call and run GNU's: those are host programs'
# (scripts/, objtool, the build tools); the check at the end lists them and
# fails if one of them made something in the image. GNU's ar, nm, objcopy
# and strip still run (archives, symbol maps, the raw images).
#
# Seven, from a pxx checkout: seven -w -c 8 -- 'bash tools/nodisx/linux/allpxx/allpxx.sh'
# Output in $SEVEN_CACHE/lx/allpxx: out/ (the O= tree), config, commit.txt,
# kcc.log, ld.log, as.log, build.log, boot.log, check.txt.
# The disk image is .boot-disk-job.sh's ($SEVEN_CACHE/lx/disk/disk.img).
# goal-linux-compiled-entirely-by-pxx
set -e -o pipefail
export KBUILD_BUILD_USER=builder KBUILD_BUILD_HOST=host KBUILD_BUILD_TIMESTAMP='Tue Dec 29 00:00:00 UTC 2026'
L=$SEVEN_CACHE/lx
A=$L/allpxx
D=$L/disk
R=$PWD
# STAGE=boot: the tree of the last run, checked and booted again
if [ "${STAGE:-}" != boot ]; then
mkdir -p "$A/bin"
rm -rf -- "$A/out"
mkdir -p "$A/out"
{ git -C "$R" log -1 --format='%H %s'; git -C "$R" status --short | grep -v '^??' || true; } > "$A/commit.txt"
make compiler/pascal26 > /dev/null 2>&1 || { cp stable_linux_amd64/default/pinned compiler/pascal26; make compiler/pascal26 2>&1 | tail -1; }
PXX_HOME=$R compiler/pascal26 tools/nodisx/ld/ld.c "$A/bin/nld" > /dev/null
cat > "$A/bin/ld" <<EOF
#!/bin/sh
# \`ld -v\` alone is the linker half of the kernel's version line
# (scripts/mkcompile_h); nld links the image, so nld answers. ld-version.sh
# (Kconfig's minimum-version check) asks --version, and GNU ld answers that.
[ "\$#" = 1 ] && [ "\$1" = -v ] && [ -n "\$NLD_VERSION" ] && { echo "\$NLD_VERSION"; exit 0; }
case "\$1" in --version|-v|-V) exec /usr/bin/ld "\$@" ;; esac
# gcc's driver links (host programs: scripts/, objtool, build tools)
case " \$* " in *" -plugin "*|*" -dynamic-linker "*) echo "gnu-ld	\$PWD	\$*" >> "$A/ld.log"; exec /usr/bin/ld "\$@" ;; esac
# Kconfig's and kbuild's linker probes (tools-support-relr.sh: mktemp files)
o=; p=; for a in "\$@"; do [ "\$p" = -o ] && o=\$a; p=\$a; done
case "\$o" in /tmp/*|*.tmp_*) echo "probe-ld	\$PWD	\$*" >> "$A/ld.log"; exec /usr/bin/ld "\$@" ;; esac
echo "nld	\$PWD	\$*" >> "$A/ld.log"
exec "$A/bin/nld" "\$@"
EOF
cat > "$A/bin/as" <<EOF
#!/bin/sh
o=; p=; for a in "\$@"; do [ "\$p" = -o ] && o=\$a; p=\$a; done
echo "gnu-as	\$PWD	\$o" >> "$A/as.log"
exec /usr/bin/as "\$@"
EOF
cat > "$A/bin/kcc" <<EOF
#!/bin/sh
exec python3 "$R/tools/nodisx/linux/allpxx/kcc.py" "\$@"
EOF
chmod +x "$A/bin/ld" "$A/bin/as" "$A/bin/kcc"
: > "$A/kcc.log"; : > "$A/ld.log"; : > "$A/as.log"
export PXX=$R/compiler/pascal26 PXX_HOME=$R KCC_LOG=$A/kcc.log KCC_GCC=/usr/bin/gcc
# the kernel's version line: "Linux version ... (KCC_VERSION, NLD_VERSION)"
PXXREV=$(git -C "$R" describe --always --dirty)
export KCC_VERSION="pxx (pascal26 generation 26, $PXXREV) via kcc.py, gcc-compatible flags"
export NLD_VERSION="pxx nld (tools/nodisx/ld, compiled by pxx, $PXXREV)"
export COMPILER_PATH=$A/bin
MK="make -s O=$A/out CC=$A/bin/kcc LD=$A/bin/ld"
cd "$L/linux-6.18"
$MK tinyconfig
./scripts/config --file "$A/out/.config" -e 64BIT -e PRINTK -e EARLY_PRINTK -e TTY \
  -e SERIAL_8250 -e SERIAL_8250_CONSOLE -e BINFMT_ELF -e BINFMT_SCRIPT \
  -e PROC_FS -e SYSFS -e DEVTMPFS -e DEVTMPFS_MOUNT \
  -e BLOCK -e PCI -e VIRTIO_MENU -e VIRTIO -e VIRTIO_PCI -e VIRTIO_BLK \
  -e EXT2_FS -e MULTIUSER -e FUTEX -e POSIX_TIMERS -e UNIX98_PTYS -e FILE_LOCKING
$MK olddefconfig
cp "$A/out/.config" "$A/config"
if [ -f "$L/t64d/.config" ]; then
  # CC_VERSION_TEXT names pxx here and gcc there; every other line must match
  grep -v '^CONFIG_CC_VERSION_TEXT=' "$A/config" > "$A/config.cmp"
  grep -v '^CONFIG_CC_VERSION_TEXT=' "$L/t64d/.config" > "$A/config.t64d"
  cmp -s "$A/config.cmp" "$A/config.t64d" && echo "config: the same as gcc's disk build (t64d), but for CC_VERSION_TEXT" || echo "config: DIFFERS from t64d"
fi
# KEEP=1: make -k, so one run lists every object pxx could not make
$MK ${KEEP:+-k} -j"${JOBS:-8}" bzImage > "$A/build.log" 2>&1 || {
  tail -30 "$A/build.log"
  echo "failed: $(grep -cE '^(FAIL|REFUSED)' "$A/kcc.log")"
  grep -E '^(FAIL|REFUSED)' "$A/kcc.log" | cut -f1,3
  grep -E '^pascal26:[0-9]+: error' "$A/build.log" | sort | uniq -c | sort -rn | head -40
  exit 1; }
tail -5 "$A/build.log"
ls -l "$A/out/arch/x86/boot/bzImage"
fi
sha256sum "$A/out/arch/x86/boot/bzImage" "$A/config"
cd "$R"
python3 tools/nodisx/linux/allpxx/check.py "$A" > "$A/check.txt" && ck=0 || ck=$?
grep -vE '^    (\.\./|\.tmp_)' "$A/check.txt"
cp "$D/disk.img" "$D/run.img"
timeout 90 qemu-system-x86_64 -m 256 -nographic -no-reboot -kernel "$A/out/arch/x86/boot/bzImage" \
  -drive file="$D/run.img",format=raw,if=virtio \
  -append "console=ttyS0 earlyprintk=serial,ttyS0 panic=-1 root=/dev/vda rw init=/init" \
  > "$A/boot.log" 2>&1 || true
tail -14 "$A/boot.log"
echo "shell done: $(grep -c 'PXX-SHELL: done' "$A/boot.log" || true)"
echo "version line: $(grep -m1 -o "Linux version.*" "$A/boot.log" || true)"
# the setup's own output, against gcc's disk boot
# Memory: names the kernel's own sizes, which differ
pat='BIOS-e820|Console:|VGA|vesa|EDD|Command line|DMI'
if [ -f "$L/boot-disk-gcc.log" ]; then
  grep -E "$pat" "$L/boot-disk-gcc.log" | sed 's/^\[[ 0-9.]*\] //' > "$A/setup-gcc.txt" || true
  grep -E "$pat" "$A/boot.log" | sed 's/^\[[ 0-9.]*\] //' > "$A/setup-pxx.txt" || true
  if cmp -s "$A/setup-gcc.txt" "$A/setup-pxx.txt"; then echo "setup output: SAME as gcc's ($(wc -l < "$A/setup-pxx.txt") lines)"; else echo "setup output: DIFFERS"; diff "$A/setup-gcc.txt" "$A/setup-pxx.txt" | head -20; fi
fi
echo "setup _end: $(nm "$A/out/arch/x86/boot/setup.elf" | awk '$3 == "_end" {print $1}')"
exit "$ck"
