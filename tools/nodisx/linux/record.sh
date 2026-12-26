#!/bin/sh
# record.sh: write the Linux recipe that onsite.sh runs on the target.
#
# HOST SIDE, as the other parts' record.sh (iso/build.sh runs it with
# NODISX_WORK set). Fetches the pinned tarball (sources.lock), makes the
# configuration (x86_64_defconfig with pc.config on top: the drivers a PC
# install boots from built in, no modules, no initramfs), and builds the
# kernel once here with every generator the build calls on the host --
# flex, bison, bc, perl, python3, openssl, pahole -- recorded
# (genrec.sh), so that the target needs none of them. Writes
# $NODISX_WORK/recipe/linux/:
#   onsite.sh        the entry point
#   config           the .config onsite.sh builds with
#   genrec.sh genrec/   the recorded generator calls (genrec/calls lists them)
#   tools/           tools/nodisx's ld, ar, nm, objcopy (also strip and
#                    objdump -r) and libelf (for objtool), built on site
#   VERSION SHA256 RECIPE
# JOBS: parallel jobs for the host build (default 4). Needs the host's gcc,
# binutils, libelf, flex, bison, bc, and whatever else the build uses.
# feature-nodisx-linux-recipe
set -eu
T=$(cd "$(dirname "$0")" && pwd)
N=$T/..
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
V=$(awk '$1 ~ /^linux-[0-9.]*\.tar\.xz$/ { sub(/^linux-/, "", $1); sub(/\.tar\.xz$/, "", $1); print $1 }' "$N/sources.lock" | tail -1)
[ -n "$V" ] || { echo "record: no linux tarball in sources.lock" >&2; exit 1; }
"$N/fetch.sh" "linux-$V.tar.xz"
R=$W/recipe/linux
B=$W/linux-rec
rm -rf "$R" "$B"
mkdir -p "$R/genrec" "$R/tools/libelf" "$B/gbin"
xz -dc "$W/dl/linux-$V.tar.xz" | tar -C "$B" -xf -
cp "$T/genrec.sh" "$R/genrec.sh"
chmod +x "$R/genrec.sh"
# only the generators this host has: one it lacks stays absent on site too
: > "$R/generators"
for g in flex bison bc perl python3 python openssl pahole; do
    command -v "$g" > /dev/null 2>&1 || continue
    ln -s "$R/genrec.sh" "$B/gbin/$g"
    echo "$g" >> "$R/generators"
done
export GENREC_MODE=record GENREC_DIR="$R/genrec" GENREC_BASE="$B"
export PATH="$B/gbin:$PATH"
K="ARCH=x86_64 KBUILD_BUILD_USER=nodisx KBUILD_BUILD_HOST=nodisx"
cd "$B"
make -C "linux-$V" O=../obj $K defconfig > "$B/config.log" 2>&1
# pc.config on top
grep -v '^#' "$T/pc.config" | while IFS= read -r l; do
    [ -n "$l" ] || continue
    k=${l%%=*}; v=${l#*=}
    case $v in
    y) "linux-$V/scripts/config" --file obj/.config -e "$k" ;;
    n) "linux-$V/scripts/config" --file obj/.config -d "$k" ;;
    \"*) v=${v#\"}; v=${v%\"}; "linux-$V/scripts/config" --file obj/.config --set-str "$k" "$v" ;;
    *) "linux-$V/scripts/config" --file obj/.config --set-val "$k" "$v" ;;
    esac
done
make -C "linux-$V" O=../obj $K olddefconfig >> "$B/config.log" 2>&1
# what did not stick (a dependency missing): said, not fatal
grep -v '^#' "$T/pc.config" | while IFS= read -r l; do
    [ -n "$l" ] || continue
    k=${l%%=*}; v=${l#*=}
    case $v in
    n) grep -q "^CONFIG_$k=" obj/.config && echo "record: CONFIG_$k is still set" ;;
    *) grep -q "^CONFIG_$k=$v\$" obj/.config || echo "record: CONFIG_$k=$v did not stick" ;;
    esac
done
cp obj/.config "$R/config"
echo "record: building Linux $V here, generators recorded"
make -C "linux-$V" O=../obj $K -j"${JOBS:-4}" bzImage > "$B/build.log" 2>&1 || { tail -30 "$B/build.log"; exit 1; }
cmp -s obj/.config "$R/config" || { echo "record: the build changed .config" >&2; exit 1; }
for f in ld/ld.c ar/ar.c nm/nm.c objcopy/objcopy.c libelf/libelf.c libelf/libelf.h libelf/gelf.h; do
    cp "$N/$f" "$R/tools/$f" 2>/dev/null || { mkdir -p "$R/tools/$(dirname "$f")"; cp "$N/$f" "$R/tools/$f"; }
done
cp "$T/onsite.sh" "$R/onsite.sh"
chmod +x "$R/onsite.sh"
echo "$V" > "$R/VERSION"
grep "^linux-$V.tar.xz " "$N/sources.lock" | awk '{print $2 "  " $1}' > "$R/SHA256"
(cd "$N/../.." && git rev-parse HEAD 2>/dev/null || echo unknown) > "$R/RECIPE"
echo "record: generators the build called:"
awk '{print "  " $2}' "$R/genrec/calls" | sort | uniq -c
rm -rf "$B"
echo "record: recipe in $R"
