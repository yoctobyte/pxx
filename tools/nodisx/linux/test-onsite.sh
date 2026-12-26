#!/bin/sh
# test-onsite.sh: record.sh here, then onsite.sh in a sandbox where the
# host's flex, bison, bc, perl, python, openssl, pahole, binutils and gcc
# are gone, with the ladder's gcc (C/lx/gd2, mounted at /mnt/gl) and pxx.
# Seven, in a pxx checkout with compiler/pascal26 built.
# JOBS (default 4) for onsite.sh; RECORD=0 reuses the recipe.
# feature-nodisx-linux-recipe
set -eu
C=${C:?}
X=$C/lxr
export NODISX_WORK=$X
if [ "${RECORD:-1}" = 1 ]; then JOBS=8 sh tools/nodisx/linux/record.sh; fi
GD=$C/lx/gd2
# crtl's headers as this checkout has them (the ladder reads its own copy)
cp -r lib/crtl/include/. "$GD/mnt/gl/crtl-include/"
cp tools/nodisx/gcc47/as.sh "$GD/mnt/gl/libexec/gcc/x86_64-pc-linux-gnu/15.2.0/as.real"
# ld.sh as this checkout has it, and its thread-safe anchor (newer than
# the ladder install this test reuses)
LX=$GD/mnt/gl/libexec/gcc/x86_64-pc-linux-gnu/15.2.0
sed 's|^here=.*|here=/mnt/gl/libexec/gcc/x86_64-pc-linux-gnu/15.2.0|' tools/nodisx/gcc47/ld.sh > "$LX/ld.real"
chmod +x "$LX/ld.real"
[ -f "$LX/pxxrt-anchor-ts.o" ] || PXX_HOME=$PWD compiler/pascal26 --emit-obj --shared-runtime --threadsafe tools/nodisx/gcc47/pxxrt-anchor.c "$LX/pxxrt-anchor-ts.o" > /dev/null
M=""
for t in flex bison yacc bc perl python3 python openssl pahole as ld ld.bfd ld.gold nm objcopy objdump strip readelf ar ranlib gcc cc g++ c++ x86_64-linux-gnu-gcc x86_64-linux-gnu-ld x86_64-linux-gnu-as; do
    for d in /usr/bin /bin /usr/local/bin; do
        [ -e "$d/$t" ] || continue
        r=$(readlink -f "$d/$t")
        case " $M " in *" $r "*) ;; *) M="$M --ro-bind /dev/null $r" ;; esac
    done
done
O=$X/onsite-work
mkdir -p "$O" "$X/dest"
N=$PWD/compiler/pascal26
J=${JOBS:-4}
/usr/bin/time -v bwrap --bind / / $M --tmpfs "$C/g47cxx2" --tmpfs "$C/g15v" --tmpfs /mnt --ro-bind "$GD/mnt/gl" /mnt/gl --dev /dev --proc /proc \
    env ONSITE_KEEP_GOING=${ONSITE_KEEP_GOING:-0} PATH=/mnt/gl/bin:/usr/bin:/bin HOSTPATH=/mnt/gl/bin:/usr/bin:/bin DL="$X/dl" JOBS=$J PXX="$N" PXX_HOME="$PWD" CC=gcc \
    sh "$X/recipe/linux/onsite.sh" "$O" "$X/dest" > "$X/onsite-j$J.log" 2>&1 || { tail -50 "$X/onsite-j$J.log"; exit 1; }
grep -E "onsite:|Elapsed|Maximum resident" "$X/onsite-j$J.log"
ls -la "$X/dest/boot"
