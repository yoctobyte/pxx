#!/bin/sh
# seven job: the compiler, the current recipe files over the recorded
# recipe, onsite.sh with make -k, and every failure listed.
export C=$SEVEN_CACHE
cp stable_linux_amd64/default/pinned compiler/pascal26 && make compiler/pascal26 > /tmp/mk.log 2>&1 || exit 3
R=$C/lxr/recipe/linux
cp tools/nodisx/linux/genrec.sh tools/nodisx/linux/onsite.sh "$R/"
for t in ld/ld.c objcopy/objcopy.c nm/nm.c ar/ar.c; do cp "tools/nodisx/$t" "$R/tools/$t"; done
ONSITE_KEEP_GOING=${KG:-1} RECORD=${REC:-0} JOBS=${JOBS:-8} sh tools/nodisx/linux/test-onsite.sh
L=$C/lxr/onsite-work/build.log
grep -E " error:|fatal error|undefined reference|is not supported" "$L" | grep -v visibility | sort | uniq -c | sort -rn | head -40
echo "--- pxx errors with the line before"
grep -B1 -E "^pascal26:[0-9]+: error" "$L" | head -60
echo "--- objects that failed"
grep -E "^make\[[0-9]+\]: \*\*\* \[" "$L" | sed 's/.*\] //' | sort -u | head -40
