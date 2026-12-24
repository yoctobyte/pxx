#!/bin/sh
# asdiff.sh G14WORK OUTDIR: assemble what gcc 14 emits for each libstdc++
# source with GNU as AND pxx's as.sh, and list the objects whose disassembly
# differs (addresses and jump targets normalised away). An encoding bug in
# pxx's assembler shows up as a differing instruction. The compile lines come
# from `make -n -B -o Makefile` (no automake re-run) in each libstdc++ directory. Needs GNU as and objdump on
# the box; PXX and PXX_HOME exported, as for build.sh. A diagnostic: nothing
# in the recipe runs it.
W=${1:?G14WORK}; O=${2:?OUTDIR}
L=$W/build/x86_64-pc-linux-gnu/libstdc++-v3
PAS=$W/../g47cxx2/pxxbin/as
# GNU as by absolute path: the ladder's PATH puts pxxbin first, and a bare
# `as` there is pxx's own, which compares pxx with itself
GAS=${GAS:-/usr/bin/as}
mkdir -p "$O"
norm() {
  objdump -d --no-show-raw-insn "$1" |
    sed -E 's/^ *[0-9a-f]+:\t//; s/ [0-9a-f]+ <[^>]*>/ T/g; s/ +# .*//' |
    grep -vE '^(nop|xchg +%ax,%ax|data16|cs nopw|nopw|nopl)' | grep -vE 'file format|^$'
}
n=0
for d in src/c++98 src/c++11 src/c++17 src/c++20 libsupc++; do
  [ -d "$L/$d" ] || continue
  cd "$L/$d" || continue
  make -n -B -o Makefile $(ls *.lo 2>/dev/null) 2>/dev/null | grep -- '--mode=compile' | sed 's/.*--mode=compile *//' > "$O/cmds" || true
  while IFS= read -r cmd; do
    n=$((n + 1))
    src=$(printf '%s\n' "$cmd" | grep -oE '[^ ]+\.cc' | tail -1)
    s=$(printf '%s\n' "$cmd" | sed -E "s/ -o [^ ]+\.lo/ /; s/ -c / -S -o $(printf '%s' "$O" | sed 's/[\/&]/\\&/g')\/s$n.s /")
    sh -c "$s" > /dev/null 2>&1 || { echo "skip $d $src"; continue; }
    "$GAS" -o "$O/g$n.o" "$O/s$n.s" 2>/dev/null || { echo "gas-fail $d $src"; continue; }
    "$PAS" -o "$O/p$n.o" "$O/s$n.s" > "$O/p$n.log" 2>&1 || { echo "pxx-as-fail $d $src"; continue; }
    norm "$O/g$n.o" > "$O/g$n.d"; norm "$O/p$n.o" > "$O/p$n.d"
    if ! cmp -s "$O/g$n.d" "$O/p$n.d"; then
      echo "DIFF $n $d $src $(diff "$O/g$n.d" "$O/p$n.d" | grep -c '^[<>]')"
    fi
  done < "$O/cmds"
done
echo "$n objects compared"
