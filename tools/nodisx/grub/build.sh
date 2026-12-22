#!/bin/sh
# build.sh TARBALL PREFIX [PLATFORM...]: GRUB 2.14 built by pxx on the build
# host, installed under PREFIX as `make install` does (bin/grub-mkrescue,
# lib/grub/i386-pc, lib/grub/x86_64-efi, ...). PLATFORM: i386-pc and/or
# x86_64-efi (default both). For Nodisx's lib/stage-grub.sh, which builds the
# same tarball with gcc.
#
# HOST SIDE, unlike the other nodisx recipes: GRUB's build needs gcc's
# configure probes, its preprocessor (the symbol and command lists), binutils
# (ld -r for the modules, objcopy, strip), flex, bison and gawk. What pxx
# does is every COMPILE: configure runs with gcc, then make runs with
# pxxcc.py as TARGET_CC (kernel, modules) and as CC (grub-mkimage and the
# other tools installed), and a compile pxx fails stops the build. Only the
# build-time helpers (BUILD_CC: build-grub-mkfont, the module verifier) are
# gcc's; they do not ship.
#
#   PXX=/path/to/pascal26 sh tools/nodisx/grub/build.sh grub-2.14.tar.xz /opt/grub
#
# Env: PXX (default: this tree's compiler/pascal26), JOBS (default 2),
# WORK (default PREFIX.build; emptied first). Needs gcc, make, flex, bison,
# python3, and gawk or mawk (GRUB's genmoddep.awk uses gawk's asorti; with
# mawk, asorti.awk supplies it).
set -eu
T=$(cd "$(dirname "$0")" && pwd)
usage="usage: build.sh TARBALL PREFIX [PLATFORM...]"
TARBALL=$(cd "$(dirname "${1:?$usage}")" && pwd)/$(basename "$1")
PREFIX=${2:?$usage}
shift 2
[ $# -gt 0 ] || set -- i386-pc x86_64-efi
PXX=${PXX:-$(cd "$T/../../.." && pwd)/compiler/pascal26}
JOBS=${JOBS:-2}
mkdir -p "$PREFIX"; PREFIX=$(cd "$PREFIX" && pwd)
WORK=${WORK:-$PREFIX.build}
rm -rf "$WORK"
mkdir -p "$WORK/predef"
WORK=$(cd "$WORK" && pwd)
tar -C "$WORK" -xf "$TARBALL"
S=$(ls -d "$WORK"/grub-*/ | head -1); S=${S%/}

# gcc's predefines, each #undef'd first (pxxcc.py says why)
predef() { gcc "$@" -dM -E - < /dev/null | sed 's/^#define \([A-Za-z0-9_]*\).*/#undef \1\n&/'; }
predef -std=gnu99 -m32 -ffreestanding > "$WORK/predef/predef32.h"
predef -std=gnu99 -m64 -ffreestanding > "$WORK/predef/predef64.h"
predef -std=gnu99 > "$WORK/predef/predefh.h"

# the compiler make sees, as CC and TARGET_CC (pxxcc.py tells them apart)
printf '#!/bin/sh\nexec python3 -I %s "$@"\n' "$T/pxxcc.py" > "$WORK/pxx-cc"
chmod +x "$WORK/pxx-cc"
# gawk, or mawk given asorti.awk: only where the program comes from a file
# (genmoddep.awk), since an -f makes mawk read a program text as input
if command -v gawk > /dev/null; then AWKP=gawk
else
  printf '#!/bin/sh\ncase " $* " in *" -f "*) exec mawk -f %s "$@" ;; esac\nexec mawk "$@"\n' "$T/asorti.awk" > "$WORK/awk"
  chmod +x "$WORK/awk"; AWKP=$WORK/awk
fi
export PXX PXXGRUB_PREDEF="$WORK/predef"

for plat in "$@"; do
  t=${plat%%-*} p=${plat#*-}
  b=$WORK/build-$plat; mkdir -p "$b"
  echo "build.sh: $plat: configure (gcc)"
  ( cd "$b" && "$S/configure" --prefix="$PREFIX" --target="$t" --with-platform="$p" \
      --disable-werror --disable-grub-mount --disable-device-mapper --disable-libzfs \
      > configure.log 2>&1 ) || { echo "build.sh: $plat: configure failed ($b/configure.log)" >&2; exit 1; }
  echo "build.sh: $plat: make (every compile by pxx)"
  # i386-pc: configure picks -Wl,--image-base for the kernel; the address
  # must be the text's, as for the gcc build
  ex=; [ "$plat" = i386-pc ] && ex=TARGET_IMG_BASE_LDOPT=-Wl,-Ttext
  ( cd "$b" && make -j"$JOBS" TARGET_CC="$WORK/pxx-cc" CC="$WORK/pxx-cc" AWK="$AWKP" $ex \
      > make.log 2>&1 && make install TARGET_CC="$WORK/pxx-cc" CC="$WORK/pxx-cc" AWK="$AWKP" $ex \
      > install.log 2>&1 ) || { grep "pxxcc.py:" "$b/make.log" | head -5 >&2; tail -5 "$b/make.log" >&2
                               echo "build.sh: $plat: make failed ($b/make.log)" >&2; exit 1; }
  echo "build.sh: $plat: installed"
done
echo "build.sh: GRUB under $PREFIX"
