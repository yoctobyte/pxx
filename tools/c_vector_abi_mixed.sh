#!/bin/bash
# c_vector_abi_mixed.sh COMPILER OUTDIR NAME [FLAGS]: test/NAME_callee.c and
# test/NAME_caller.c as pxx and as gcc objects, linked pxx+pxx, pxx+gcc and
# gcc+pxx, at -O0 and -O2; each program's output is test/NAME.expected.
# feature-c-gnu-vector-types
C=$1; T=$2; N=$3; F=$4
one() { # A B LABEL
  gcc "$T/$N.$1.o" "$T/$N.$2.o" -o "$T/$N.exe" 2> /dev/null || { echo "$N $3: link failed"; exit 1; }
  tools/expect_same.sh "$N $3" "$("$T/$N.exe")" "$(cat "test/$N.expected")" || exit 1
}
gcc -w -Wno-psabi -O1 -c "test/${N}_callee.c" -o "$T/$N.ga.o" || exit 1
gcc -w -Wno-psabi -O1 -c "test/${N}_caller.c" -o "$T/$N.gb.o" || exit 1
for o in -O0 -O2; do
  "$C" $o $F --emit-obj "test/${N}_callee.c" "$T/$N.pa.o" > /dev/null || exit 1
  "$C" $o $F --emit-obj "test/${N}_caller.c" "$T/$N.pb.o" > /dev/null || exit 1
  one pa pb "$o pxx+pxx"
  one pa gb "$o pxx callee, gcc caller"
  one ga pb "$o gcc callee, pxx caller"
done
