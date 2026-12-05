#!/bin/bash
# check_i386_regparm.sh <compiler> <workprefix>
# -mregparm=3 -mrtd -freg-struct-return on i386 (feature-c-i386-regparm-and-rtd): the pxx side
# (test/c_i386_regparm_rtd.c) and the gcc side (..._main.c), both built so,
# linked by gcc -m32. Every call crosses the compilers: regparm prefixes, a
# 64-bit and a struct argument in registers, regparm(0)/cdecl/stdcall,
# variadic, function pointers both ways, an external called from pxx,
# and -freg-struct-return results of 4/8 bytes (registers) and 12 (memory). The
# expected output is gcc's own, all-gcc build of the same two files.
set -u
PXX=$1; W=$2
fail() { echo "check_i386_regparm: FAIL: $*"; exit 1; }
"$PXX" --target=i386 --freestanding --private-runtime -mregparm=3 -mrtd -freg-struct-return --emit-obj \
  test/c_i386_regparm_rtd.c "$W".o > /dev/null || fail "compile"
exp='123 20000000026 33 50 7
7 24 20 100
15 5265 456
9 8 3 4 10 18 1 3 5
3134642'
if gcc -m32 -mregparm=3 -mrtd -freg-struct-return -no-pie -w -o "$W"_gcc test/c_i386_regparm_rtd_main.c "$W".o 2> "$W".err; then
  got=$("$W"_gcc) || fail "program exited $?"
  [ "$got" = "$exp" ] || fail "output differs:
$got"
else
  grep -q "skipping incompatible\|cannot find\|No such file" "$W".err || fail "gcc -m32 link: $(head -2 "$W".err)"
  echo "check_i386_regparm: (no 32-bit libc; link skipped)"
fi
echo "check_i386_regparm: OK"
