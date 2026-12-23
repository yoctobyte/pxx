#!/bin/sh
# onsite.sh WORKDIR [DESTDIR]: build a drmhost, Rainyday's user-space GPU
# driver process (Linux's DRM drivers on drm-kmod and FreeBSD's LinuxKPI),
# entirely with pxx, a POSIX shell and toybox-level tools (xzcat, tar,
# sha256sum, sed). No gcc, binutils, make, bash, awk or python:
# - the compile list was recorded on the build host (record.sh, from a
#   logged gcc build) and comes in `units`, with the generated headers
#   and patched sources in the tarball;
# - the Makefile's objcopy --redefine-syms is pxx's --redefine-syms;
# - the archives are never made: pxx --link takes the objects, with ld's
#   --wrap for the two PCI registration hooks.
#
#   DL=/iso/dl PXX=pxx sh /iso/recipe/gpu-virtio/onsite.sh /tmp/gpu [/mnt/target]
#
# DL: the directory holding the source tarball (sources.list names it and
# its sum). PXX: the pxx compiler (default `pxx`). JOBS: parallel compiles
# (default 2). RECIPE: the recipe directory (default: this script's). With
# DESTDIR, installs DESTDIR/sbin/drmhost-<target>. Exit status 0 only if
# every unit compiled and the link succeeded. The tarball's sources are GPL
# (Linux's DRM, drm-kmod's gplv2 LinuxKPI), BSD (FreeBSD, drm-kmod) and MIT
# (Rainyday); they are compiled here and travel as source.
set -eu
R=${RECIPE:-$(cd "$(dirname "$0")" && pwd)}
DL=${DL:?set DL to the directory with the source tarball}
PXX=${PXX:-pxx}
JOBS=${JOBS:-2}
WORK=${1:?usage: onsite.sh WORKDIR [DESTDIR]}
DEST=${2:-}
read -r TARGET < "$R/target"

read -r name sum < "$R/sources.list"
echo "$sum  $DL/$name" | sha256sum -c - > /dev/null || { echo "onsite: $name: checksum mismatch" >&2; exit 1; }
mkdir -p "$WORK/src" "$WORK/obj"
xzcat "$DL/$name" | tar -xf - -C "$WORK/src"
S=$WORK/src
# every root of the recorded build, as the tarball holds it
subst="s|@R@|$S/r|g; s|@K@|$S/k|g; s|@F@|$S/f|g; s|@L@|$S/l|g; s|@A@|$S/a|g; s|@G@|$S/g|g"
K="--freestanding -msse2 --system-libs -include $S/r/docs/rump-pxx/harness/gcc-predef.h --redefine-syms=$S/r/drivers/gpu/redefine.syms"

# one compile: the unit line's words, the roots made into paths
unit() {
  obj=$1; kind=$2; dir=$3; src=$4; shift 4
  o=$WORK/obj/$obj
  set -- $(echo "$*" | sed "$subst")
  dir=$(echo "$dir" | sed "$subst")
  src=$(echo "$src" | sed "$subst")
  case $kind in
    k) set -- $K "$@" ;;
    p) set -- $K --redefine-sym=vmap=lkpi_vmap_unused --redefine-sym=vunmap=lkpi_vunmap_unused "$@" ;;
    h) set -- --shared-runtime --threadsafe "$@" ;;
  esac
  # the build directory must not reach the binary (__FILE__ in WARN_ON and
  # friends)
  set -- -ffile-prefix-map="$S=/usr/src/drmhost" "$@"
  # the exit status goes in the .fail file: above 128 the compile was
  # KILLED (137 = SIGKILL, nearly always the kernel's OOM killer when JOBS
  # compiles do not fit in memory), and then the log holds no error line
  ( cd "$dir" && "$PXX" --emit-obj "$@" "$src" "$o" ) > "$o.log" 2>&1 || echo $? > "$o.fail"
}

i=0
while read -r line; do
  # shellcheck disable=SC2086 -- a unit line is words
  unit $line &
  i=$((i + 1))
  if [ "$i" -ge "$JOBS" ]; then wait; i=0; fi
done < "$R/units"
wait
n=0
for f in "$WORK"/obj/*.fail; do
  [ -e "$f" ] || continue
  rc=$(cat "$f")
  why=$(grep -m1 error "${f%.fail}.log")
  if [ "${rc:-0}" -gt 128 ]; then
    why="killed by signal $((rc - 128))"
    [ "$rc" = 137 ] && why="$why (SIGKILL: most likely out of memory; try a smaller JOBS)"
  fi
  echo "onsite: FAILED $(basename "$f" .fail): ${why:-exit $rc, no error line in ${f%.fail}.log}" >&2
  n=$((n + 1))
done
[ "$n" = 0 ] || exit 1

list=
while read -r obj rest; do list="$list $WORK/obj/$obj"; done < "$R/units"
# shellcheck disable=SC2086
"$PXX" --link --threadsafe --wrap=linux_pci_register_driver --wrap=linux_pci_register_drm_driver \
  -o "$WORK/drmhost-$TARGET" $list > "$WORK/link.log" 2>&1 \
  || { echo "onsite: pxx --link failed:" >&2; grep -v '^function-sections' "$WORK/link.log" | tail -n 20 >&2; exit 1; }
echo "onsite: $WORK/drmhost-$TARGET ($(wc -l < "$R/units") objects)"

if [ -n "$DEST" ]; then
  mkdir -p "$DEST/sbin"
  cp "$WORK/drmhost-$TARGET" "$DEST/sbin/drmhost-$TARGET"
  chmod 755 "$DEST/sbin/drmhost-$TARGET"
  echo "onsite: installed into $DEST"
fi
