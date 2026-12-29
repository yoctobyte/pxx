#!/bin/sh
# record.sh: write the ntfs-3g recipe (ntfsprogs' mkntfs, ntfsresize and
# ntfsfix, with libntfs-3g linked in; GPL-2.0-or-later, libntfs-3g
# LGPL-2.0-or-later) that onsite.sh replays on the target. For Nodisx:
# shrinking a Windows partition to make room. The FUSE driver (ntfs-3g
# itself) is not built.
#
# HOST SIDE, the only step that needs gcc. configure and one `make V=1` run
# here ONCE; config.h (the one generated source) travels in gen.tar, units
# and link come from the make log (../lib/units-from-make.sh, libtool's
# compile and link lines). configure: static only, no FUSE driver, no
# crypto (ntfsdecrypt), no libuuid (mkntfs makes its own GUIDs), no hd
# (libhd), no plugins. The gcc build stays in $W/ntfs-3g-ref (test.sh
# compares its shrink with the pxx build's).
#
#   NODISX_WORK=/data/tmp/nodisx tools/nodisx/ntfs-3g/record.sh
set -eu
export LC_ALL=C
T=$(cd "$(dirname "$0")" && pwd)
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
TARBALL=ntfs-3g_ntfsprogs-2022.10.3.tgz
PROGS="mkntfs ntfsresize ntfsfix"
"$T/../fetch.sh" "$TARBALL" > /dev/null
REF=$W/ntfs-3g-ref
R=$W/recipe/ntfs-3g
rm -rf "$REF" "$R"
mkdir -p "$REF" "$R"
tar -xzf "$W/dl/$TARBALL" -C "$REF" --strip-components=1
cd "$REF"
./configure --disable-shared --enable-static --disable-ntfs-3g --disable-mtab \
  --disable-crypto --without-uuid --without-hd --disable-plugins --disable-ldconfig \
  --disable-posix-acls --disable-xattr-mappings --disable-extras \
  > "$W/ntfs-3g-configure.log" 2>&1
make -j3 V=1 > "$W/ntfs-3g-build.log" 2>&1
for p in ntfsprogs/mkntfs ntfsprogs/ntfsresize ntfsprogs/ntfsfix; do
  [ -x "$p" ] || { echo "record: gcc build made no $p" >&2; exit 1; }
done
echo "$TARBALL $(sha256sum "$W/dl/$TARBALL" | cut -d' ' -f1)" > "$R/sources.list"
# shellcheck disable=SC2086
sh "$T/../lib/units-from-make.sh" "$REF" "$W/ntfs-3g-build.log" $PROGS \
  | awk -v u="$R/units" -v l="$R/link" '/^%%$/ { s = 1; next } { print > (s ? l : u) }'
grep -q 'MISSING-ARCHIVE' "$R/link" && { echo "record: an archive on a link line was not built in the log" >&2; exit 1; }
tar -cf "$R/gen.tar" config.h
cp "$T/onsite.sh" "$R/onsite.sh"
git -C "$T" rev-parse HEAD > "$R/RECIPE" 2>/dev/null || echo unknown > "$R/RECIPE"
echo "recipe: $R ($(wc -l < "$R/units") units)"
awk '{ printf "  %s links %d objects\n", $1, NF - 1 }' "$R/link"
