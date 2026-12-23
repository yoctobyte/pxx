#!/bin/sh
# record.sh WORK RECIPEDIR: write the gcc 4.7.4 recipe onsite.sh replays.
#
# HOST SIDE. WORK is a finished `GCC47_PROBES=pxx build.sh pxx WORK` (it
# logged every pxx compile and link in WORK/pxxlog/cmds.txt); record.py
# turns it into units, archives, links, libgcc, install and gen.tar, and this
# adds what onsite.sh needs beside them: the tarballs' sums, pxx's ar
# source, the as and ld wrappers, the runtime anchor and the smoke test.
#
#   sh tools/nodisx/gcc47/record.sh /data/tmp/g47 /data/tmp/recipe/gcc47
set -eu
T=$(cd "$(dirname "$0")" && pwd)
W=${1:?usage: record.sh WORK RECIPEDIR}
R=${2:?usage: record.sh WORK RECIPEDIR}
mkdir -p "$R"
python3 -I "$T/record.py" "$W" "$R"
cp "$T/SHA256" "$T/onsite.sh" "$T/as.sh" "$T/ld.sh" "$T/pxxrt-anchor.c" "$T/smoke.c" "$T/smoke.expected" "$T/smoke.cc" "$T/smoke-cxx.expected" "$T/smoke-eh.cc" "$T/smoke-eh.expected" "$T/crtl-cxx-fix.sh" "$R/"
cp "$T/../ar/ar.c" "$R/ar.c"
git -C "$T" rev-parse HEAD > "$R/RECIPE" 2>/dev/null || echo unknown > "$R/RECIPE"
echo "recipe: $R"
