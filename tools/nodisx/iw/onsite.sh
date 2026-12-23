#!/bin/sh
# onsite.sh WORKDIR [DESTDIR]: build iw from the recipe with only pxx, a POSIX
# shell and toybox-level tools (zcat, xzcat, tar, sha256sum). No gcc or make:
# the units and link line were recorded on the build host (record.sh), and
# iw's two generated files come in gen.tar. iw's tarball is .tar.xz, so the
# xz recipe (and its xzcat) comes first.
#
#   DL=/iso/dl PXX=pxx sh /iso/recipe/iw/onsite.sh /tmp/iw [/mnt/target]
#
# DL: the directory holding the two tarballs named in sources.list. PXX: the
# pxx compiler (default `pxx`). JOBS: parallel compiles (default 2). RECIPE:
# the recipe directory (default: this script's). With DESTDIR, installs
# DESTDIR/sbin/iw. Exit status 0 only if every unit compiled, iw linked, and
# `iw --version` and `iw help` work (help walks the whole __cmd link set).
set -eu
R=${RECIPE:-$(cd "$(dirname "$0")" && pwd)}
DL=${DL:?set DL to the directory with the source tarballs}
PXX=${PXX:-pxx}
JOBS=${JOBS:-2}
WORK=${1:?usage: onsite.sh WORKDIR [DESTDIR]}
DEST=${2:-}

mkdir -p "$WORK/src/libnl-tiny" "$WORK/src/iw" "$WORK/obj" "$WORK/bin"
while read -r name sum; do
  echo "$sum  $DL/$name" | sha256sum -c - > /dev/null || { echo "onsite: $name: checksum mismatch" >&2; exit 1; }
  case $name in
    libnl-tiny-*) zcat "$DL/$name" | tar -xf - -C "$WORK/src/libnl-tiny" --strip-components=1 ;;
    *) xzcat "$DL/$name" | tar -xf - -C "$WORK/src/iw" --strip-components=1 ;;
  esac
done < "$R/sources.list"
tar -xf "$R/gen.tar" -C "$WORK/src/iw"

i=0
while read -r line; do
  (
    eval "set -- $line"
    obj=$1; dir=$2; src=$3; shift 3
    o=$WORK/obj/$(echo "$obj" | tr / _)
    cd "$WORK/src/$dir"
    "$PXX" --emit-obj --function-sections --shared-runtime \
      -ffile-prefix-map="$WORK/src=/usr/src/iw" "$@" "$src" "$o" > "$o.log" 2>&1 || : > "$o.fail"
  ) &
  i=$((i + 1))
  if [ "$i" -ge "$JOBS" ]; then wait; i=0; fi
done < "$R/units"
wait
for f in "$WORK"/obj/*.fail; do
  [ -e "$f" ] || continue
  echo "onsite: FAILED $(basename "$f" .fail): $(grep -m1 error "${f%.fail}.log")" >&2
  exit 1
done

while read -r prog objs; do
  list=
  for obj in $objs; do list="$list $WORK/obj/$(echo "$obj" | tr / _)"; done
  # shellcheck disable=SC2086 -- the object list is words
  "$PXX" --link -o "$WORK/bin/$prog" $list > "$WORK/link-$prog.log" 2>&1 || { tail -n 5 "$WORK/link-$prog.log" >&2; exit 1; }
done < "$R/link"

"$WORK/bin/iw" --version | grep -q '^iw version 6\.17' || { echo "onsite: iw --version" >&2; exit 1; }
n=$("$WORK/bin/iw" help 2>&1 | grep -c '^	dev <devname>' || true)
[ "$n" -gt 50 ] || { echo "onsite: iw help lists $n dev commands; the __cmd link set is short" >&2; exit 1; }

if [ -n "$DEST" ]; then
  mkdir -p "$DEST/sbin"
  cp "$WORK/bin/iw" "$DEST/sbin/iw"
  chmod 755 "$DEST/sbin/iw"
fi
echo "iw: ok ($(wc -l < "$R/units") units)"
