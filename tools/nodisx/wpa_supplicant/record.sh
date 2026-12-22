#!/bin/sh
# record.sh: write the wpa_supplicant recipe (wpa_supplicant, wpa_cli,
# wpa_passphrase: WiFi for Nodisx installs) that onsite.sh replays on the
# target. Asked for by a Nodisx session; feature-nodisx-wpa-supplicant-recipe.
#
# HOST SIDE, the only step that needs gcc. Two sources:
#   wpa_supplicant 2.11 (BSD-3-Clause; tarball signed by Jouni Malinen)
#   libnl-tiny, OpenWrt's small libnl (LGPL-2.1), pinned to a commit
# The .config is given here, the smallest set that joins a WPA2-PSK network:
#   CONFIG_DRIVER_NL80211 on libnl-tiny (CONFIG_LIBNL_TINY)
#   CONFIG_TLS=internal, CONFIG_INTERNAL_LIBTOMMATH: no OpenSSL
#   CONFIG_CTRL_IFACE (wpa_cli), CONFIG_BACKEND=file, getrandom()
#   no D-Bus, WPS, P2P, EAP methods or SAE
# libnl-tiny is built by hand from its CMakeLists' source list (no cmake on
# the host is needed). Every gcc run goes through a logging wrapper; that log
# becomes the recipe through units-from-cclog.py:
#   units   one line per object: obj, directory, source, its -D/-I flags
#   link    one line per program: its objects (libnl-tiny's spelled out)
# Nothing is generated: wpa_supplicant's Makefile writes no headers.
# libnl-tiny's headers need struct ucred, so everything gets -D_GNU_SOURCE
# (OpenWrt builds it so too). The gcc build stays in $W/wpa-ref for test.sh.
#
#   NODISX_WORK=/data/tmp/nodisx tools/nodisx/wpa_supplicant/record.sh
set -eu
T=$(cd "$(dirname "$0")" && pwd)
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
WPA=wpa_supplicant-2.11.tar.gz
NL=libnl-tiny-40493a655d.tar.gz
"$T/../fetch.sh" "$WPA" "$NL" > /dev/null
REF=$W/wpa-ref
R=$W/recipe/wpa_supplicant
rm -rf "$REF" "$R"
mkdir -p "$REF/libnl-tiny" "$REF/wpa_supplicant" "$R"
tar -xzf "$W/dl/$NL" -C "$REF/libnl-tiny" --strip-components=1
tar -xzf "$W/dl/$WPA" -C "$REF/wpa_supplicant" --strip-components=1

CCLOG=$W/wpa-cc.log
: > "$CCLOG"
export CCLOG
cat > "$W/wpa-cclog.sh" <<'EOF'
#!/bin/sh
q=
for a in "$@"; do q="$q '$(printf %s "$a" | sed "s/'/'\\\\''/g")'"; done
printf 'cd %s && gcc%s\n' "$(pwd -P)" "$q" >> "${CCLOG:?}"
exec gcc "$@"
EOF
chmod +x "$W/wpa-cclog.sh"
CC=$W/wpa-cclog.sh

cd "$REF/libnl-tiny"
mkdir -p obj
for s in $(sed -n '/^SET(SOURCES/,/)/p' CMakeLists.txt | grep -o '[a-z_]*\.c'); do
  "$CC" -O2 -D_GNU_SOURCE -Iinclude -c "$s" -o "obj/${s%.c}.o"
done
ar rcs libnl-tiny.a obj/*.o

cd "$REF/wpa_supplicant/wpa_supplicant"
cat > .config <<'EOF'
CONFIG_DRIVER_NL80211=y
CONFIG_LIBNL_TINY=y
CONFIG_TLS=internal
CONFIG_INTERNAL_LIBTOMMATH=y
CONFIG_CTRL_IFACE=y
CONFIG_BACKEND=file
CONFIG_GETRANDOM=y
EOF
make -j3 V=1 CC="$CC" EXTRA_CFLAGS="-D_GNU_SOURCE -I$REF/libnl-tiny/include" \
  LDFLAGS="-L$REF/libnl-tiny" > "$W/wpa-build.log" 2>&1
for p in wpa_supplicant wpa_cli wpa_passphrase; do
  [ -x "$p" ] || { echo "record: gcc build made no $p" >&2; exit 1; }
done

for f in "$WPA" "$NL"; do
  echo "$f $(sha256sum "$W/dl/$f" | cut -d' ' -f1)"
done > "$R/sources.list"
python3 -I "$T/../lib/units-from-cclog.py" "$REF" "$CCLOG" "$R"
cp "$T/onsite.sh" "$R/onsite.sh"
git -C "$T" rev-parse HEAD > "$R/RECIPE" 2>/dev/null || echo unknown > "$R/RECIPE"
echo "recipe: $R ($(wc -l < "$R/units") units; $(wc -l < "$R/link") programs)"
