#!/bin/bash
# check_i386_obj.sh <compiler> <workprefix>
# The i386 object writer, as GRUB i386-pc needs it (test/c_i386_object_writer_gaps.c):
#   1. aliases are defined symbols, the program links with gcc -m32 and prints
#      the expected line (pxx --link takes no i386 objects; gcc is the linker);
#   2. never_defined (called only by a dead static) is not an UND symbol;
#   3. .module_license is its own section and holds the string;
#   4. .bss holds none of big_table's 400,000 bytes;
#   5. .text is small: no TInterfacedObject release chain rooted by its slots.
set -u
PXX=$1; W=$2
fail() { echo "check_i386_obj: FAIL: $*"; exit 1; }
"$PXX" --target=i386 --freestanding --private-runtime --emit-obj \
  test/c_i386_object_writer_gaps.c "$W".o > /dev/null || fail "compile"
nm "$W".o | grep -q " U never_defined" && fail "dead external never_defined is named"
nm "$W".o | grep -q " T alias_fn" || fail "alias_fn is not a defined symbol"
lic=$(objcopy -O binary --only-section=.module_license "$W".o /dev/stdout 2>/dev/null | tr -d '\0')
[ "$lic" = "LICENSE=GPLv3+" ] || fail ".module_license holds '$lic'"
bss=$(size -A "$W".o | awk '$1==".bss"{print $2}')
[ "${bss:-0}" -lt 100000 ] || fail ".bss is $bss: the extern array's slot is reserved"
txt=$(size -A "$W".o | awk '$1==".text"{print $2}')
[ "${txt:-0}" -lt 6000 ] || fail ".text is $txt: the class release chain is still rooted"
dat=$(size -A "$W".o | awk '$1==".data"{print $2}')
[ "${dat:-0}" -lt 600 ] || fail ".data is $dat: dead runtime string literals are still carried"
if gcc -m32 -no-pie -o "$W"_gcc test/c_i386_object_writer_gaps_main.c "$W".o 2> "$W".err; then
  got=$("$W"_gcc) || fail "gcc-linked program exited $?"
  [ "$got" = "15 42 7 hi from pxx" ] || fail "output '$got', expected '15 42 7 hi from pxx'"
else
  grep -q "skipping incompatible\|cannot find\|No such file" "$W".err || fail "gcc -m32 link: $(head -2 "$W".err)"
  echo "check_i386_obj: (no 32-bit libc; link skipped)"
fi
echo "check_i386_obj: OK (.text $txt, .data $dat, .bss $bss)"
