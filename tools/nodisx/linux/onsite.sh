#!/bin/sh
# onsite.sh WORK [DESTDIR]: build the recorded Linux on the target, with
# gcc (the installed ladder), pxx, make and the target's sh tools only.
#
# Environment: DL (the directory with linux-VERSION.tar.xz), JOBS (default
# 1), HOSTPATH (the target's own bin directories; default PATH), PXX (pxx,
# default `pxx` on PATH), CC (default gcc). In WORK: pxx builds
# tools/nodisx's ld, ar, nm and objcopy (strip, objdump and readelf are objcopy
# under those names), gcc builds libelf for objtool, the recorded
# generators are put where flex, bison, bc, perl and the rest would be,
# and the kernel is built with the recorded config. The result:
# DESTDIR/boot/vmlinuz, DESTDIR/boot/config and DESTDIR/boot/System.map.
# WORK can be deleted afterwards. feature-nodisx-linux-recipe
set -eu
R=$(cd "$(dirname "$0")" && pwd -P)
W=${1:?usage: onsite.sh WORK [DESTDIR]}
D=${2:-}
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
V=$(cat "$R/VERSION")
DL=${DL:?set DL to the directory with linux-$V.tar.xz}
P=${PXX:-pxx}
CC=${CC:-gcc}
export PATH="$W/bin:${HOSTPATH:-$PATH}"
mkdir -p "$W/bin" "$W/libelf/include" "$W/libelf/lib"
(cd "$DL" && sha256sum -c "$R/SHA256") > /dev/null || { echo "onsite: linux-$V.tar.xz does not match its sha256" >&2; exit 1; }
echo "onsite: the binutils part, by pxx"
for t in ld ar nm objcopy; do "$P" "$R/tools/$t/$t.c" "$W/bin/$t" > "$W/$t.log" 2>&1 || { cat "$W/$t.log"; exit 1; }; done
ln -sf objcopy "$W/bin/strip"
ln -sf objcopy "$W/bin/objdump"
ln -sf objcopy "$W/bin/readelf"
ln -sf ar "$W/bin/ranlib"
cp "$R/tools/libelf/libelf.h" "$R/tools/libelf/gelf.h" "$W/libelf/include/"
$CC -O2 -I"$W/libelf/include" -c "$R/tools/libelf/libelf.c" -o "$W/libelf/libelf.o"
ar rcs "$W/libelf/lib/libelf.a" "$W/libelf/libelf.o"
cat > "$W/bin/pkg-config" <<EOF
#!/bin/sh
case "\$*" in
*--cflags*) echo "-I$W/libelf/include" ;;
*--libs*) echo "-L$W/libelf/lib -lelf" ;;
esac
exit 0
EOF
chmod +x "$W/bin/pkg-config"
while read -r g; do ln -sf "$R/genrec.sh" "$W/bin/$g"; done < "$R/generators"
export GENREC_MODE=replay GENREC_DIR="$R/genrec" GENREC_BASE="$W"
# ONSITE_RESUME=1 and a tree from an earlier run: make goes on in it (a
# recipe's test, after a fix to the tools); otherwise a fresh tree
if [ "${ONSITE_RESUME:-0}" = 1 ] && [ -f "$W/obj/.config" ] && [ -d "$W/linux-$V" ]; then
    echo "onsite: resuming in the tree of an earlier run"
else
    echo "onsite: unpacking Linux $V"
    rm -rf "$W/linux-$V" "$W/obj"
    xz -dc "$DL/linux-$V.tar.xz" | tar -C "$W" -xf -
    mkdir -p "$W/obj"
    cp "$R/config" "$W/obj/.config"
fi
K="ARCH=x86_64 CC=$CC HOSTCC=$CC LD=ld AR=ar NM=nm OBJCOPY=objcopy OBJDUMP=objdump READELF=readelf STRIP=strip"
K="$K HOSTPKG_CONFIG=pkg-config KBUILD_BUILD_USER=nodisx KBUILD_BUILD_HOST=nodisx"
# a ladder gcc configured before ld.sh called itself GNU ld has no
# HAVE_GAS_HIDDEN and warns at every visibility attribute; defconfig's
# CONFIG_WERROR makes that fatal
KCFLAGS=${KCFLAGS:--Wno-error=attributes}
export KCFLAGS
# The EFI stub builds its own KBUILD_CFLAGS (no KCFLAGS) and still gets
# CONFIG_WERROR's -Werror: with such a gcc the Makefiles see no WERROR
# (the config, and so the record's keys, stay as they are).
printf 'int __attribute__((visibility("hidden"))) x;\n' > "$W/vis.c"
if ! $CC -Werror -c "$W/vis.c" -o /dev/null 2> /dev/null; then
    echo "onsite: $CC has no visibility attribute (a ladder gcc older than ld.sh's GNU ld --version): building without -Werror"
    K="$K CONFIG_WERROR="
fi
cd "$W"
make -C "linux-$V" O=../obj $K olddefconfig > "$W/config.log" 2>&1 || { cat "$W/config.log"; exit 1; }
# The toolchain probes (CC_HAS_*, AS_VERSION, ...) answer for this gcc
# and these tools, not the record host's: what changed is said, and the
# config built with is the one installed. A change that makes the build
# call a generator the record lacks fails there, by key.
if ! cmp -s "$W/obj/.config" "$R/config"; then
    echo "onsite: the config here differs from the record's (toolchain probes):"
    diff "$R/config" "$W/obj/.config" | grep '^[<>] CONFIG_' | sed 's/^/  /' || true
fi
echo "onsite: building Linux $V with ${JOBS:-1} job(s)"
# ONSITE_KEEP_GOING=1: make -k, every failure in one run (a recipe's test)
kg=; [ "${ONSITE_KEEP_GOING:-0}" = 1 ] && kg=-k
make -C "linux-$V" O=../obj $K $kg -j"${JOBS:-1}" bzImage > "$W/build.log" 2>&1 || { tail -40 "$W/build.log"; exit 1; }
mkdir -p "$D/boot"
cp "$W/obj/arch/x86/boot/bzImage" "$D/boot/vmlinuz"
cp "$W/obj/.config" "$D/boot/config"
cp "$W/obj/System.map" "$D/boot/System.map"
echo "onsite: Linux $V in $D/boot/vmlinuz"
