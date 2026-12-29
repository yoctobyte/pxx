#!/bin/sh
# onsite.sh WORKDIR [DESTDIR]: build mkntfs, ntfsresize and ntfsfix
# (ntfs-3g's ntfsprogs, libntfs-3g linked in) from the recipe with only pxx,
# a POSIX shell and toybox-level tools (zcat, tar, sha256sum).
#
#   DL=/iso/dl PXX=pxx sh /iso/recipe/ntfs-3g/onsite.sh /tmp/ntfs [/mnt/target]
#
# DL: the directory holding the tarball named in sources.list. PXX: the pxx
# compiler (default `pxx`). JOBS: parallel compiles (default 2). RECIPE: the
# recipe directory (default: this script's). With DESTDIR, installs
# DESTDIR/sbin/{mkntfs,ntfsresize,ntfsfix}. Exit status 0 only if every unit
# compiled, every program linked and the smoke test passed: a 64 MiB NTFS
# made, checked, shrunk to 40 MiB with a dry run first, checked again.
# WORKDIR starts afresh.
set -eu
R=${RECIPE:-$(cd "$(dirname "$0")" && pwd)}
DL=${DL:?set DL to the directory with the source tarball}
PXX=${PXX:-pxx}
JOBS=${JOBS:-2}
WORK=${1:?usage: onsite.sh WORKDIR [DESTDIR]}
DEST=${2:-}

read -r name sum < "$R/sources.list"
echo "$sum  $DL/$name" | sha256sum -c - > /dev/null || { echo "onsite: $name: checksum mismatch" >&2; exit 1; }
rm -rf "$WORK"; mkdir -p "$WORK/src" "$WORK/obj" "$WORK/bin"
zcat "$DL/$name" | tar -xf - -C "$WORK/src" --strip-components=1
tar -xf "$R/gen.tar" -C "$WORK/src"

# every object some program links, once
awk '{ for (i = 2; i <= NF; i++) if (!s[$i]++) print $i }' "$R/link" > "$WORK/objs"
i=0
while read -r obj; do
  line=$(grep -m1 "^$obj " "$R/units") || { echo "onsite: no unit for $obj" >&2; exit 1; }
  o=$WORK/obj/$(echo "$obj" | tr / _)
  (
    # shellcheck disable=SC2086 -- the flags are words, with configure's quoting
    set -- $line
    dir=$2; src=$3; shift 3
    cd "$WORK/src/$dir"
    ( eval "\"\$PXX\" --emit-obj --function-sections --shared-runtime -ffile-prefix-map=\"\$WORK/src=/usr/src/ntfs-3g\" $* \"\$src\" \"\$o\"" \
      ) > "$o.log" 2>&1 || : > "$o.fail"
  ) &
  i=$((i + 1))
  if [ "$i" -ge "$JOBS" ]; then wait; i=0; fi
done < "$WORK/objs"
wait
for f in "$WORK"/obj/*.fail; do
  [ -e "$f" ] || continue
  echo "onsite: FAILED $(basename "$f" .fail): $(grep -m1 error "${f%.fail}.log")" >&2
  exit 1
done
while read -r prog pobjs; do
  list=
  for obj in $pobjs; do list="$list $WORK/obj/$(echo "$obj" | tr / _)"; done
  # shellcheck disable=SC2086
  "$PXX" --link -o "$WORK/bin/$prog" $list > "$WORK/link-$prog.log" 2>&1 \
    || { tail -n 5 "$WORK/link-$prog.log" >&2; exit 1; }
done < "$R/link"

# smoke: make a 64 MiB NTFS, check it, dry-run a shrink to 40 MiB, shrink, check
B=$WORK/bin img=$WORK/smoke.img
fail() { echo "onsite: ntfs smoke test: $*" >&2; exit 1; }
rm -f "$img"; : > "$img"; truncate -s 64M "$img"
"$B/mkntfs" -q -F -f -L nodisx "$img" > "$WORK/smoke.log" 2>&1 || { cat "$WORK/smoke.log" >&2; fail "mkntfs"; }
"$B/ntfsresize" --check --force "$img" >> "$WORK/smoke.log" 2>&1 || fail "ntfsresize --check on the fresh volume"
"$B/ntfsresize" --info --force "$img" > "$WORK/smoke-info.log" 2>&1 || { cat "$WORK/smoke-info.log" >&2; fail "ntfsresize --info"; }
grep -q 'You might resize at' "$WORK/smoke-info.log" || fail "ntfsresize --info gave no smallest size"
"$B/ntfsresize" --no-action --force --size 40M "$img" >> "$WORK/smoke.log" 2>&1 || fail "the dry run"
echo y | "$B/ntfsresize" --force --size 40M "$img" >> "$WORK/smoke.log" 2>&1 || { tail -5 "$WORK/smoke.log" >&2; fail "the shrink"; }
"$B/ntfsresize" --check --force "$img" >> "$WORK/smoke.log" 2>&1 || fail "ntfsresize --check after the shrink"
# (no ntfsfix -n here: after a shrink in an image file it reports the alternate
# boot sector BAD, with gcc's ntfsfix too; the --check above is the test)
echo "onsite: $B/mkntfs $B/ntfsresize $B/ntfsfix"

if [ -n "$DEST" ]; then
  mkdir -p "$DEST/sbin"
  for p in mkntfs ntfsresize ntfsfix; do
    cp "$B/$p" "$DEST/sbin/$p.nodisx" && mv -f "$DEST/sbin/$p.nodisx" "$DEST/sbin/$p"
    chmod 755 "$DEST/sbin/$p"
  done
fi
echo "ntfs-3g: ok ($(wc -l < "$R/units") units)"
