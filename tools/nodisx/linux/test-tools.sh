#!/bin/sh
# test-tools.sh: Linux 6.18 tinyconfig built twice with the ladder's gcc,
# pxx's as and tools/nodisx/{ar,ld}: once with tools/nodisx's nm, objcopy
# and libelf (objtool linked against it), once with binutils' nm/objcopy
# and elfutils. The bzImage and System.map must be the same bytes.
# Seven, in a pxx checkout with compiler/pascal26 built. C: the cache
# (lx/gd2 the ladder, lx/linux-6.18 the source, lx/nar/ar, lx/nld).
# feature-nodisx-linux-recipe
set -eu
C=${C:?}
N=$PWD/compiler/pascal26
export PXX=$N PXX_HOME=$PWD
B=$C/lx/nb
mkdir -p "$B/libelf/include" "$B/libelf/lib"
$N tools/nodisx/nm/nm.c "$B/nm" > /dev/null
$N tools/nodisx/objcopy/objcopy.c "$B/objcopy" > /dev/null
cp tools/nodisx/libelf/libelf.h tools/nodisx/libelf/gelf.h "$B/libelf/include/"
gcc -O2 -I"$B/libelf/include" -c tools/nodisx/libelf/libelf.c -o "$B/libelf/libelf.o"
"$C/lx/nar/ar" rcs "$B/libelf/lib/libelf.a" "$B/libelf/libelf.o"
cat > "$B/pkg-config" <<PC
#!/bin/sh
case "\$*" in
*--cflags*) echo "-I$B/libelf/include" ;;
*--libs*) echo "-L$B/libelf/lib -lelf" ;;
esac
exit 0
PC
chmod +x "$B/pkg-config"
GD=$C/lx/gd2
cp tools/nodisx/gcc47/as.sh "$GD/mnt/gl/libexec/gcc/x86_64-pc-linux-gnu/15.2.0/as.real"
L=$C/lx/linux-6.18
for v in ${VARIANTS:-mine gnu}; do
    O=$C/lx/tt-$v${TAG:-}
    K="ARCH=x86_64 CC=/mnt/gl/bin/gcc LD=$C/lx/nld AR=$C/lx/nar/ar HOSTCC=gcc HOSTCXX=g++ O=$O"
    K="$K KBUILD_BUILD_TIMESTAMP=2026-12-26 KBUILD_BUILD_USER=nodisx KBUILD_BUILD_HOST=nodisx KBUILD_BUILD_VERSION=1"
    if [ $v = mine ]; then K="$K NM=$B/nm OBJCOPY=$B/objcopy HOSTPKG_CONFIG=$B/pkg-config"; fi
    W="bwrap --bind / / --tmpfs $C/g47cxx2 --tmpfs /mnt --ro-bind $GD/mnt/gl /mnt/gl --dev /dev --proc /proc --chdir $L"
    mkdir -p "$O"
    [ -f "$O/.config" ] || $W make $K tinyconfig > "$C/lx/tt-$v${TAG:-}.cfg.log" 2>&1
    if $W make $K -j${JOBS:-4} bzImage > "$C/lx/tt-$v${TAG:-}.log" 2>&1; then echo "$v: built"; else echo "$v: FAILED"; grep -B2 -E "error|Error" "$C/lx/tt-$v${TAG:-}.log" | head -20; exit 1; fi
done
if true; then
    ldd "$C/lx/tt-mine${TAG:-}/tools/objtool/objtool" | grep -i elf && echo "mine: objtool uses a shared libelf" || echo "mine: objtool has no shared libelf"
fi
cmp "$C/lx/tt-mine${TAG:-}/System.map" "$C/lx/tt-gnu/System.map" && echo "System.map: same"
cmp "$C/lx/tt-mine${TAG:-}/arch/x86/boot/bzImage" "$C/lx/tt-gnu/arch/x86/boot/bzImage" && echo "bzImage: same"
