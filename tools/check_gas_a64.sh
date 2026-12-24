#!/bin/sh
# check_gas_a64.sh <compiler> <workprefix> [file.S]
#
# An aarch64 .S file assembled by pxx (gasfront.inc + casm_a64.inc) against
# clang's integrated assembler: every PROGBITS section's bytes and every
# relocation (offset, type, symbol, addend) must be the same. Skips (exit 0,
# says so) when clang or llvm-objcopy/llvm-readelf are not installed.
# feature-aarch64-kernel-mode-codegen
set -u
PXX=$1; W=$2; SRC=${3:-test/gas_a64_kernel.S}
pick() { for c in "$@"; do command -v "$c" > /dev/null 2>&1 && { echo "$c"; return; }; done; }
CC=$(pick clang clang-21 clang-20 clang-19 clang-18)
OC=$(pick llvm-objcopy llvm-objcopy-21 llvm-objcopy-20 llvm-objcopy-19 llvm-objcopy-18)
RE=$(pick llvm-readelf llvm-readelf-21 llvm-readelf-20 llvm-readelf-19 llvm-readelf-18)
[ -n "$CC" ] && [ -n "$OC" ] && [ -n "$RE" ] || { echo "check_gas_a64: SKIP (no clang/llvm tools)"; exit 0; }
"$PXX" --target=aarch64 --emit-obj --freestanding "$SRC" "$W"_p.o > "$W"_p.log 2>&1 \
  || { echo "check_gas_a64: FAIL: pxx refused $SRC:"; cat "$W"_p.log; exit 1; }
"$CC" --target=aarch64-linux-gnu -ffreestanding -fno-pic -c "$SRC" -o "$W"_c.o \
  || { echo "check_gas_a64: FAIL: clang refused $SRC"; exit 1; }
rc=0
for sec in $("$RE" -S "$W"_c.o | awk '/PROGBITS/ {print $2}'); do
  "$OC" -O binary --only-section="$sec" "$W"_p.o "$W"_p.bin
  "$OC" -O binary --only-section="$sec" "$W"_c.o "$W"_c.bin
  cmp -s "$W"_p.bin "$W"_c.bin || { echo "check_gas_a64: FAIL: section $sec differs"; rc=1; }
done
for o in p c; do
  "$RE" -r "$W"_$o.o | awk 'NF>=5 && $1 ~ /^[0-9a-f]+$/ {print $1,$3,$5,$6,$7}' > "$W"_$o.rel
done
diff "$W"_p.rel "$W"_c.rel > "$W"_rel.diff || { echo "check_gas_a64: FAIL: relocations differ:"; head -20 "$W"_rel.diff; rc=1; }
[ $rc = 0 ] && echo "check_gas_a64: OK ($SRC)"
exit $rc
