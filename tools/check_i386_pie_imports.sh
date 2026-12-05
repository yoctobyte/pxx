#!/usr/bin/env bash
# check_i386_pie_imports.sh PXX WORKDIR -- an i386 pxx object that writes and
# reads glibc's optind/environ/stderr links into a gcc -m32 PIE with -z text
# and prints what gcc's own build prints.
# bug-a-i386-object-reads-an-imported-variable-pc-relatively-so-a-pie-refuses-it
set -u
PXX=$1; W=$2
fail() { echo "check_i386_pie_imports: FAIL: $*"; exit 1; }
SRC=test/c_i386_imported_data_in_a_pie.c
MAIN=test/c_i386_imported_data_in_a_pie_main.c
"$PXX" --target=i386 --system-libs --emit-obj $SRC "$W".o > /dev/null || fail "compile"
nm "$W".o | grep -q "pxx_never_defined_anywhere" && fail "an import only dead code reads is named"
objdump -dr "$W".o | grep -q "R_386_PC32.*\(optind\|environ\|stderr\)" && fail ".text reaches an import PC-relatively"
if ! gcc -m32 -O2 -o "$W"_gcc -w $SRC $MAIN 2> "$W".err; then
  grep -q "skipping incompatible\|cannot find\|No such file" "$W".err || fail "gcc -m32: $(head -2 "$W".err)"
  echo "check_i386_pie_imports: (no 32-bit libc; link skipped)"; exit 0
fi
want=$("$W"_gcc 2>/dev/null)
gcc -m32 -pie -Wl,-z,text -o "$W"_pie $MAIN "$W".o 2> "$W".err || fail "PIE link: $(head -2 "$W".err)"
got=$("$W"_pie 2> "$W".stderr) || fail "PIE run exited $?"
[ "$got" = "$want" ] || fail "PIE printed '$got', gcc '$want'"
grep -q "pie: through stderr" "$W".stderr || fail "nothing reached stderr"
gcc -m32 -no-pie -o "$W"_np $MAIN "$W".o 2> "$W".err || fail "no-PIE link: $(head -2 "$W".err)"
[ "$("$W"_np 2>/dev/null)" = "$want" ] || fail "no-PIE output differs"
echo "check_i386_pie_imports: OK ($got)"
