#!/bin/sh
# test-onsite.sh: record.sh here, then onsite.sh in a sandbox where the
# host's flex, bison, bc, perl, python, openssl, pahole, binutils and gcc
# are gone, with the ladder's gcc (GD, default C/lx/gd2, mounted at
# /mnt/gl; HIDE: the work directories it was built in) and pxx.
# Seven, in a pxx checkout with compiler/pascal26 built.
# JOBS (default 4) for onsite.sh; RECORD=0 reuses the recipe.
# feature-nodisx-linux-recipe
set -eu
C=${C:?}
X=$C/lxr
export NODISX_WORK=$X
if [ "${RECORD:-1}" = 1 ]; then JOBS=8 sh tools/nodisx/linux/record.sh; fi
GD=${GD:-$C/lx/gd2}   # the installed ladder (DESTDIR of tools/nodisx/gcc/install.sh)
# crtl's headers as this checkout has them (the ladder reads its own copy)
cp -r lib/crtl/include/. "$GD/mnt/gl/crtl-include/"
LX=$GD/mnt/gl/libexec/gcc/x86_64-pc-linux-gnu/15.2.0
# as.sh and ld.sh as this checkout has them: behind the wrappers of an
# install that has as.real/ld.real (gd2), or in place of as and ld
A=as; L=ld; [ -f "$LX/as.real" ] && A=as.real; [ -f "$LX/ld.real" ] && L=ld.real
cp tools/nodisx/gcc47/as.sh "$LX/$A"
sed 's|^here=.*|here=/mnt/gl/libexec/gcc/x86_64-pc-linux-gnu/15.2.0|' tools/nodisx/gcc47/ld.sh > "$LX/$L"
chmod +x "$LX/$A" "$LX/$L"
[ -f "$LX/pxxrt-anchor-ts.o" ] || PXX_HOME=$PWD compiler/pascal26 --emit-obj --shared-runtime --threadsafe tools/nodisx/gcc47/pxxrt-anchor.c "$LX/pxxrt-anchor-ts.o" > /dev/null
# the work directories the ladder was built in (their paths are baked into
# gcc: --with-as, the header directory), hidden so it uses /mnt/gl's
H=""
for h in ${HIDE:-$C/g47cxx2 $C/g15v}; do H="$H --tmpfs $h"; done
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
/usr/bin/time -v bwrap --bind / / $M $H --tmpfs /mnt --ro-bind "$GD/mnt/gl" /mnt/gl --dev /dev --proc /proc \
    env ONSITE_KEEP_GOING=${ONSITE_KEEP_GOING:-0} ONSITE_RESUME=${ONSITE_RESUME:-0}PATH=/mnt/gl/bin:/usr/bin:/bin HOSTPATH=/mnt/gl/bin:/usr/bin:/bin DL="$X/dl" JOBS=$J PXX="$N" PXX_HOME="$PWD" CC=gcc \
    sh "$X/recipe/linux/onsite.sh" "$O" "$X/dest" > "$X/onsite-j$J.log" 2>&1 || { tail -50 "$X/onsite-j$J.log"; exit 1; }
grep -E "onsite:|Elapsed|Maximum resident" "$X/onsite-j$J.log"
ls -la "$X/dest/boot"
