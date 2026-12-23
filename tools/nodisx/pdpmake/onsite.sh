#!/bin/sh
# onsite.sh WORKDIR [DESTDIR]: build pdpmake from the recipe with only pxx, a
# POSIX shell and toybox-level tools (zcat, tar, sha256sum).
#
#   DL=/iso/dl PXX=pxx sh /iso/recipe/pdpmake/onsite.sh /tmp/pdpmake [/mnt/target]
#
# DL: the directory holding the tarball named in sources.list. PXX: the pxx
# compiler (default `pxx`). JOBS: parallel compiles (default 2). RECIPE: the
# recipe directory (default: this script's). With DESTDIR, installs
# DESTDIR/bin/pdpmake. Exit status 0 only if every unit compiled and pdpmake
# builds a two-rule makefile.
set -eu
R=${RECIPE:-$(cd "$(dirname "$0")" && pwd)}
DL=${DL:?set DL to the directory with the source tarball}
PXX=${PXX:-pxx}
JOBS=${JOBS:-2}
WORK=${1:?usage: onsite.sh WORKDIR [DESTDIR]}
DEST=${2:-}

read -r name sum < "$R/sources.list"
echo "$sum  $DL/$name" | sha256sum -c - > /dev/null || { echo "onsite: $name: checksum mismatch" >&2; exit 1; }
mkdir -p "$WORK/src" "$WORK/obj"
zcat "$DL/$name" | tar -xf - -C "$WORK/src" --strip-components=1

i=0
while read -r obj dir src; do
  (
    cd "$WORK/src/$dir"
    "$PXX" --emit-obj --function-sections --shared-runtime \
      -ffile-prefix-map="$WORK/src=/usr/src/pdpmake" "$src" "$WORK/obj/$obj" > "$WORK/obj/$obj.log" 2>&1 \
      || : > "$WORK/obj/$obj.fail"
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

read -r prog objs < "$R/link"
list=
for o in $objs; do list="$list $WORK/obj/$o"; done
# shellcheck disable=SC2086 -- the object list is words
"$PXX" --link -o "$WORK/$prog" $list > "$WORK/link.log" 2>&1 || { tail -n 5 "$WORK/link.log" >&2; exit 1; }

# smoke: a target from a prerequisite, then nothing to do
mkdir -p "$WORK/smoke"
printf 'out: in\n\tcp in out\n' > "$WORK/smoke/makefile"
echo hello > "$WORK/smoke/in"
(cd "$WORK/smoke" && "$WORK/$prog" > /dev/null && cmp -s in out && "$WORK/$prog" | grep -q 'up to date') \
  || { echo "onsite: pdpmake smoke test failed" >&2; exit 1; }

if [ -n "$DEST" ]; then
  mkdir -p "$DEST/bin"
  cp "$WORK/$prog" "$DEST/bin/pdpmake"
  chmod 755 "$DEST/bin/pdpmake"
fi
echo "pdpmake: ok ($(wc -l < "$R/units") units)"
