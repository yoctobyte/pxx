#!/bin/sh
# onsite.sh WORK [DESTDIR]: build gcc on the target, the ladder
#   pxx -> gcc 4.7.4 -> 4.8.5 -> 14.3 -> 15.2
# with pxx as the assembler, the linker and the C library all the way (gcc's
# as and ld are pxx's, through gcc47's as.sh and ld.sh; crtl's headers are
# the system headers).
#
#   DL=/iso/dl PXX=pxx PXX_HOME=/iso/pxx JOBS=1 sh /iso/recipe/gcc/onsite.sh /var/gcc [/mnt/target]
#
# DL: the directory with every tarball of sources.list; each is checked
# against its sha256 and nothing is downloaded. PXX: the compiler (default
# `pxx`). PXX_HOME: pxx's tree (crtl's headers). JOBS: parallel compiles
# (default 1: every rung fits 8 GB at one job, see
# feature-nodisx-gcc-ladder-every-rung-within-8-gb). TOP: the last rung,
# 47, 48, 14 or 15 (default 15). HOSTPATH: the tools after the compilers
# (default the PATH this runs with). RECIPE: the recipe directory (default
# this script's). RESUME=1: rerun with the same WORK after a stop (a power
# cut, a job limit): a rung WORK/result already says "NAME PASS" for is
# skipped and its line kept; one that started and did not pass is removed
# and built again from scratch. Without it every rung is built.
#
# The result is WORK/gTOP/prefix (bin/gcc, bin/g++), which names WORK's
# pxxbin and crtl-include by absolute path. With DESTDIR it is installed
# self-contained in DESTDIR$LIBDIR (default /usr/lib/gcc-ladder), with
# DESTDIR/usr/bin/gcc, g++, cc and c++ linked to it (install.sh), and WORK
# may be deleted afterwards. Exit 0 only if every
# rung built and its smoke programs printed their .expected; WORK/result says
# which rungs passed.
set -eu
R=${RECIPE:-$(cd "$(dirname "$0")" && pwd)}
W=${1:?usage: onsite.sh WORK [DESTDIR]}
D=${2:-}
DL=${DL:?set DL to the directory with the tarballs}
TOP=${TOP:-15}
JOBS=${JOBS:-1}
export PXX=${PXX:-pxx} PXX_HOME=${PXX_HOME:?set PXX_HOME to pxx tree}
export HOSTPATH=${HOSTPATH:-$PATH}
case $TOP in 47|48|14|15) ;; *) echo "gcc: TOP is 47, 48, 14 or 15" >&2; exit 2 ;; esac
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
DL=$(cd "$DL" && pwd -P)
say() { echo "gcc: $*"; }
# every tarball of the ladder, checked once
while read -r f s; do
  [ -f "$DL/$f" ] || { say "$f is not in $DL"; exit 1; }
  echo "$s  $DL/$f" | sha256sum -c - > /dev/null || { say "$f: checksum mismatch"; exit 1; }
done < "$R/sources.list"
RESUME=${RESUME:-0}
if [ "$RESUME" = 1 ] && [ -f "$W/result" ]; then
  # only the PASS lines survive: a FAIL, or a rung cut off, is built again
  grep ' PASS ' "$W/result" > "$W/result.keep" || :
  mv "$W/result.keep" "$W/result"
else
  : > "$W/result"
fi
# begin NAME DIR: 1 (skip) when RESUME=1 and NAME passed before; under
# RESUME=1 an unfinished rung's DIR goes first, before dl fills it
begin() {
  [ "$RESUME" = 1 ] || return 0
  if grep -q "^$1 PASS " "$W/result"; then say "$1: passed before, skipped (RESUME=1)"; return 1; fi
  case $2 in "$W"/g*) rm -rf "$2" ;; esac
  return 0
}
# a rung's tarballs in its dl/, so its script finds them and fetches nothing
dl() {
  mkdir -p "$1/dl"
  for f in $(awk '{print $2}' "$2"); do [ -f "$1/dl/$f" ] || cp "$DL/$f" "$1/dl/"; done
}
rung() {   # NAME LOG COMMAND...
  n=$1; log=$2; shift 2
  say "$n: building (log $log)"
  t0=$(date +%s)
  if "$@" > "$log" 2>&1; then
    echo "$n PASS $(( $(date +%s) - t0 ))s" >> "$W/result"; say "$n: PASS"
  else
    echo "$n FAIL" >> "$W/result"; tail -30 "$log"; say "$n: FAILED"; exit 1
  fi
}
G47=$W/g47; G48=$W/g48; G14=$W/g14; G15=$W/g15
begin 4.7.4 "$G47" && rung 4.7.4 "$W/g47.log" env DL="$DL" JOBS="$JOBS" RECIPE="$R/gcc47" sh "$R/gcc47/onsite.sh" "$G47"
last=$G47
if [ "$TOP" != 47 ]; then
  if begin 4.8.5 "$G48"; then
  dl "$G48" "$R/gcc48/SHA256"
  rung 4.8.5 "$W/g48.log" sh "$R/gcc48/build.sh" "$G47" "$G48" "$JOBS"
  fi
  last=$G48
fi
if [ "$TOP" = 14 ] || [ "$TOP" = 15 ]; then
  if begin 14.3 "$G14"; then
  dl "$G14" "$R/gcc14/SHA256"
  rung 14.3 "$W/g14.log" sh "$R/gcc14/build.sh" "$G47" "$G48" "$G14" "$JOBS"
  fi
  last=$G14
fi
if [ "$TOP" = 15 ]; then
  if begin 15.2 "$G15"; then
  dl "$G15" "$R/gcc15/SHA256"
  rung 15.2 "$W/g15.log" sh "$R/gcc15/from-gcc14.sh" "$G47" "$G14" "$G15" "$JOBS"
  fi
  last=$G15
fi
[ -z "$D" ] || G47=$G47 sh "$R/install.sh" "$last" "$D"
say "done: $last/prefix ($("$last/prefix/bin/gcc" --version | head -1))"
