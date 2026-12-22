#!/bin/sh
# record.sh: write the pdpmake recipe (a POSIX make, public domain) that
# onsite.sh replays on the target, next to GNU make in the bootstrap set.
# Asked for by a Nodisx session, which first built it by hand with pxx.
#
# HOST SIDE. pdpmake has no configure, no generated headers and no -D
# flags: its Makefile is one OBJS list, every unit at the top of the tree.
# So the units come straight from that list (one line per object: obj,
# directory, source) and the link line is the same list. A gcc build stays in
# $W/pdpmake-ref for test.sh.
#
#   NODISX_WORK=/data/tmp/nodisx tools/nodisx/pdpmake/record.sh
set -eu
T=$(cd "$(dirname "$0")" && pwd)
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
TARBALL=pdpmake-2.0.3.tar.gz
"$T/../fetch.sh" "$TARBALL" > /dev/null
REF=$W/pdpmake-ref
R=$W/recipe/pdpmake
rm -rf "$REF" "$R"
mkdir -p "$REF" "$R"
tar -xzf "$W/dl/$TARBALL" -C "$REF" --strip-components=1
make -C "$REF" -j3 > "$W/pdpmake-build.log" 2>&1
[ -x "$REF/make" ] || { echo "record: gcc build made no make" >&2; exit 1; }

objs=$(sed -n 's/^OBJS *= *//p' "$REF/Makefile")
[ -n "$objs" ] || { echo "record: no OBJS line in pdpmake's Makefile" >&2; exit 1; }
for o in $objs; do
  [ -f "$REF/${o%.o}.c" ] || { echo "record: $o has no ${o%.o}.c" >&2; exit 1; }
  echo "$o . ${o%.o}.c"
done > "$R/units"
echo "pdpmake $objs" > "$R/link"
echo "$TARBALL $(sha256sum "$W/dl/$TARBALL" | cut -d' ' -f1)" > "$R/sources.list"
cp "$T/onsite.sh" "$R/onsite.sh"
git -C "$T" rev-parse HEAD > "$R/RECIPE" 2>/dev/null || echo unknown > "$R/RECIPE"
echo "recipe: $R ($(wc -l < "$R/units") units)"
