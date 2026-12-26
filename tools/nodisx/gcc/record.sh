#!/bin/sh
# record.sh: write the gcc recipe (the ladder pxx -> 4.7.4 -> 4.8.5 -> 14.3 ->
# 15.2) that onsite.sh runs on the target.
#
# HOST SIDE, as the other parts' record.sh (iso/build.sh runs it with
# NODISX_WORK set). Fetches every tarball of the ladder into $NODISX_WORK/dl
# (fetch.sh, sources.lock), builds gcc 4.7.4 once with pxx on this host
# (gcc47/build.sh pxx, C and C++, every compile logged) and records it
# (gcc47/record.sh), then writes $NODISX_WORK/recipe/gcc/:
#   gcc47/                the recorded 4.7.4 (onsite.sh replays it with pxx)
#   gcc48/ gcc14/ gcc15/  the rungs' scripts and SHA256 (configure + make on site)
#   onsite.sh             the entry point
#   install.sh            DESTDIR: the result installed self-contained
#   sources.list          every tarball the ladder reads, with its sha256
#   RECIPE                the pxx commit
# JOBS: parallel jobs for the 4.7.4 build here (default 4). Needs the host
# tools of gcc47/build.sh (gcc's configure probes, make, python3). About 25
# minutes at -j12. Ticket: feature-nodisx-gcc-ladder-on-rainyday-userland.
set -eu
T=$(cd "$(dirname "$0")" && pwd)
N=$T/..
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
"$N/fetch.sh" gcc- gmp- mpfr- mpc-
R=$W/recipe/gcc
G=$W/gcc47-rec
rm -rf "$R"
# the record reads the build's whole make.log and command log: a build
# resumed in an old tree (gcc47/build.sh keeps a configured one) logs only
# what it remade, and every older archive member then matches no recorded
# object. A fresh tree every time. feature-nodisx-linux-recipe
rm -rf "$G"
mkdir -p "$R" "$G/dl"
for f in $(awk '{print $2}' "$N/gcc47/SHA256"); do cp "$W/dl/$f" "$G/dl/"; done
GCC47_LANGS=c,c++ GCC47_PROBES=pxx PXX=${PXX:-$(cd "$N/../.." && pwd)/compiler/pascal26} \
  sh "$N/gcc47/build.sh" pxx "$G" "${JOBS:-4}" > "$W/gcc47-build.log" 2>&1 \
  || { tail -30 "$W/gcc47-build.log" >&2; echo "record: the gcc 4.7.4 build failed (log: $W/gcc47-build.log)" >&2; exit 1; }
sh "$N/gcc47/record.sh" "$G" "$R/gcc47"
for r in gcc48 gcc14 gcc15; do
  mkdir -p "$R/$r"
  cp "$N/$r/SHA256" "$R/$r/"
done
cp "$N/gcc48/build.sh" "$R/gcc48/"
cp "$N/gcc14/build.sh" "$R/gcc14/"
cp "$N/gcc15/from-gcc14.sh" "$N/gcc15/smoke.c" "$N/gcc15/smoke.c.expected" \
   "$N/gcc15/smoke.cc" "$N/gcc15/smoke.cc.expected" "$R/gcc15/"
cp "$T/onsite.sh" "$T/install.sh" "$R/"
cat "$N/gcc47/SHA256" "$N/gcc48/SHA256" "$N/gcc14/SHA256" "$N/gcc15/SHA256" \
  | awk '!seen[$2]++ { print $2, $1 }' > "$R/sources.list"
git -C "$T" rev-parse HEAD > "$R/RECIPE" 2>/dev/null || echo unknown > "$R/RECIPE"
echo "recipe: $R ($(wc -l < "$R/sources.list") tarballs)"
