#!/bin/sh
# record.sh: write the iw recipe (nl80211 configuration and scanning: iw dev,
# iw list, iw dev wlan0 scan) that onsite.sh replays on the target. The
# optional half of a Nodisx session's WiFi request, next to wpa_supplicant.
#
# HOST SIDE, the only step that needs gcc. Two sources:
#   iw 6.17 (ISC; tarball checked against kernel.org's signed sha256sums)
#   libnl-tiny, the same pinned commit as the wpa_supplicant recipe
# iw finds libnl with pkg-config; here it is told instead, as OpenWrt does:
# NO_PKG_CONFIG=1, NLLIBNAME=libnl-tiny, -DCONFIG_LIBNL20, LIBS=-lnl-tiny.
# iw generates two files with its own scripts, and they travel PRE-GENERATED
# in gen.tar: version.c (version.sh) and nl80211-commands.inc (sed over
# nl80211.h). Every gcc run is logged; ../lib/units-from-cclog.py turns the
# log into units and link.
#
# iw's commands are a LINK SET: each is a pointer in section __cmd (and
# vendor events in vendor_event), walked from __start_ to __stop_, which pxx
# --link builds as ld does.
#
#   NODISX_WORK=/data/tmp/nodisx tools/nodisx/iw/record.sh
set -eu
T=$(cd "$(dirname "$0")" && pwd)
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
IW=iw-6.17.tar.xz
NL=libnl-tiny-40493a655d.tar.gz
"$T/../fetch.sh" "$IW" "$NL" > /dev/null
REF=$W/iw-ref
R=$W/recipe/iw
rm -rf "$REF" "$R"
mkdir -p "$REF/libnl-tiny" "$REF/iw" "$R"
tar -xzf "$W/dl/$NL" -C "$REF/libnl-tiny" --strip-components=1
tar -xJf "$W/dl/$IW" -C "$REF/iw" --strip-components=1

CCLOG=$W/iw-cc.log
: > "$CCLOG"
export CCLOG
cat > "$W/iw-cclog.sh" <<'EOF'
#!/bin/sh
q=
for a in "$@"; do q="$q '$(printf %s "$a" | sed "s/'/'\\\\''/g")'"; done
printf 'cd %s && gcc%s\n' "$(pwd -P)" "$q" >> "${CCLOG:?}"
exec gcc "$@"
EOF
chmod +x "$W/iw-cclog.sh"
CC=$W/iw-cclog.sh

cd "$REF/libnl-tiny"
mkdir -p obj
for s in $(sed -n '/^SET(SOURCES/,/)/p' CMakeLists.txt | grep -o '[a-z_]*\.c'); do
  "$CC" -O2 -D_GNU_SOURCE -Iinclude -c "$s" -o "obj/${s%.c}.o"
done
ar rcs libnl-tiny.a obj/*.o

cd "$REF/iw"
make -j3 V=1 NO_PKG_CONFIG=1 NLLIBNAME=libnl-tiny CC="$CC" \
  EXTRA_CFLAGS="-D_GNU_SOURCE -DCONFIG_LIBNL20 -I$REF/libnl-tiny/include" \
  LDFLAGS="-L$REF/libnl-tiny" LIBS=-lnl-tiny > "$W/iw-build.log" 2>&1
[ -x iw ] || { echo "record: gcc build made no iw" >&2; exit 1; }
tar -cf "$R/gen.tar" version.c nl80211-commands.inc

for f in "$IW" "$NL"; do
  echo "$f $(sha256sum "$W/dl/$f" | cut -d' ' -f1)"
done > "$R/sources.list"
python3 -I "$T/../lib/units-from-cclog.py" "$REF" "$CCLOG" "$R"
cp "$T/onsite.sh" "$R/onsite.sh"
git -C "$T" rev-parse HEAD > "$R/RECIPE" 2>/dev/null || echo unknown > "$R/RECIPE"
echo "recipe: $R ($(wc -l < "$R/units") units)"
