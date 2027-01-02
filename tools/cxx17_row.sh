#!/usr/bin/env bash
# SPDX-License-Identifier: MPL-2.0
#
# cxx17_row.sh COMPILER OUTDIR K/N TEST...
#
# The C++17 front end end to end: compile each test/<TEST>.cpp with pxx --cxx17
# and with g++, run both, and require the same output. Runs only the K-th of N
# equal slices of the list, so the Makefile can give the row as N lines, and
# testmgr makes each line a job of its own (a `bash <script>.sh COMPILER` line
# is one). As one shell loop the row was one job of 850 tests, and it always
# timed out in the full tier (bug-testmgr-cpp17-row-job-times-out-in-the-full-tier).
#
# The list itself stays in ONE place, the Makefile's CXX17_ROW; every slice gets
# all of it and picks its own part.
#
# Every test of the slice runs, and every failure is reported; the exit code is
# 1 if any failed. Without libstdc++ 15 headers or g++: NOT verified, exit 0.
set -u
cc=${1:?usage: cxx17_row.sh COMPILER OUTDIR K/N TEST...}
out=${2:?missing OUTDIR}
part=${3:?missing K/N}
shift 3
k=${part%/*}
n=${part#*/}
case "$k$n" in *[!0-9]*|'') echo "cxx17_row: bad slice '$part'"; exit 2;; esac
[ "$k" -ge 1 ] && [ "$k" -le "$n" ] || { echo "cxx17_row: bad slice '$part'"; exit 2; }

if [ ! -d /usr/include/c++/15 ] || ! command -v g++ > /dev/null; then
  echo "=== cxx17 end to end $part: libstdc++ 15 headers or g++ absent, NOT verified ==="
  exit 0
fi

total=$#
lo=$(( (k - 1) * total / n ))
hi=$(( k * total / n ))
i=0
ran=0
bad=0
for t in "$@"; do
  i=$((i + 1))
  [ "$i" -gt "$lo" ] && [ "$i" -le "$hi" ] || continue
  ran=$((ran + 1))
  b=${t##*/}
  if ! "$cc" --cxx17 -nostdinc -D__cplusplus=201703L -D__GNUG__=15 -D__x86_64__=1 -D__linux__=1 \
      -I/usr/include/c++/15 -I/usr/include/x86_64-linux-gnu/c++/15 -I/usr/lib/gcc/x86_64-linux-gnu/15/include \
      -I/usr/include/x86_64-linux-gnu -I/usr/include -include tools/cxx/gxx15-cxx17-predefs.h \
      "test/$t.cpp" "$out/cx17_$b" > "$out/cx17_$b.err" 2>&1; then
    echo "=== cxx17 $t does not compile ==="
    grep 'error' "$out/cx17_$b.err" | head -3
    bad=$((bad + 1))
    continue
  fi
  if ! g++ -w -o "$out/cx17_$b.gxx" "test/$t.cpp"; then
    echo "=== cxx17 $t: g++ does not compile it ==="
    bad=$((bad + 1))
    continue
  fi
  tools/expect_same.sh "cx17_$b" "$("$out/cx17_$b")" "$("$out/cx17_$b.gxx")" || bad=$((bad + 1))
done
echo "cxx17 end to end $part: $ran tests, $bad failed"
[ "$bad" -eq 0 ]
