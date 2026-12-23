#!/bin/sh
# onsite.sh WORKDIR [DESTDIR]: build wpa_supplicant, wpa_cli and
# wpa_passphrase from the recipe with only pxx, a POSIX shell and
# toybox-level tools (zcat, tar, sha256sum). No gcc or make: the units and
# link lines were recorded on the build host (record.sh).
#
#   DL=/iso/dl PXX=pxx sh /iso/recipe/wpa_supplicant/onsite.sh /tmp/wpa [/mnt/target]
#
# DL: the directory holding the two tarballs named in sources.list. PXX: the
# pxx compiler (default `pxx`). JOBS: parallel compiles (default 2). RECIPE:
# the recipe directory (default: this script's). With DESTDIR, installs
# DESTDIR/sbin/wpa_supplicant, wpa_cli and wpa_passphrase. Exit status 0 only
# if every unit compiled, all three linked, and wpa_passphrase gives the
# IEEE 802.11i test vector's PSK (4096 rounds of PBKDF2-HMAC-SHA1).
set -eu
R=${RECIPE:-$(cd "$(dirname "$0")" && pwd)}
DL=${DL:?set DL to the directory with the source tarballs}
PXX=${PXX:-pxx}
JOBS=${JOBS:-2}
WORK=${1:?usage: onsite.sh WORKDIR [DESTDIR]}
DEST=${2:-}

mkdir -p "$WORK/src/libnl-tiny" "$WORK/src/wpa_supplicant" "$WORK/obj" "$WORK/bin"
while read -r name sum; do
  echo "$sum  $DL/$name" | sha256sum -c - > /dev/null || { echo "onsite: $name: checksum mismatch" >&2; exit 1; }
  case $name in
    libnl-tiny-*) d=libnl-tiny ;;
    *) d=wpa_supplicant ;;
  esac
  zcat "$DL/$name" | tar -xf - -C "$WORK/src/$d" --strip-components=1
done < "$R/sources.list"

# compile every unit, JOBS at a time. A failed unit leaves OBJ.fail beside
# its log.
i=0
while read -r line; do
  (
    # shellcheck disable=SC2086 -- the flags are words
    eval "set -- $line"
    obj=$1; dir=$2; src=$3; shift 3
    o=$WORK/obj/$(echo "$obj" | tr / _)
    cd "$WORK/src/$dir"
    "$PXX" --emit-obj --function-sections --shared-runtime \
      -ffile-prefix-map="$WORK/src=/usr/src/wpa_supplicant" "$@" "$src" "$o" > "$o.log" 2>&1 || : > "$o.fail"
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

"$WORK/bin/wpa_supplicant" -v | grep -q '^wpa_supplicant v2\.11' || { echo "onsite: wpa_supplicant -v" >&2; exit 1; }
"$WORK/bin/wpa_passphrase" IEEE password \
  | grep -q 'psk=f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e' \
  || { echo "onsite: wpa_passphrase gives the wrong PSK" >&2; exit 1; }

if [ -n "$DEST" ]; then
  mkdir -p "$DEST/sbin"
  for p in wpa_supplicant wpa_cli wpa_passphrase; do
    cp "$WORK/bin/$p" "$DEST/sbin/$p"
    chmod 755 "$DEST/sbin/$p"
  done
fi
echo "wpa_supplicant: ok ($(wc -l < "$R/units") units)"
