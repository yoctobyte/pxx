#!/bin/sh
# install.sh GTOP DESTDIR: install a finished ladder rung self-contained, so
# the build directory may be deleted afterwards.
#
# GTOP is the rung's work directory (onsite.sh's WORK/g15, ...): its prefix/
# holds gcc and g++, configured with absolute paths into the BUILD tree for
# the assembler and linker (--with-as/--with-ld = g47's pxxbin) and the
# system headers (--with-native-system-header-dir = g47's crtl-include).
# Here, under DESTDIR$LIBDIR (LIBDIR default /usr/lib/gcc-ladder):
#   the prefix, copied whole (gcc finds its own cc1, libraries and headers
#   relative to the real path of its executable)
#   pxx's as and ld wrappers and their runtime anchor, also in
#   libexec/gcc/TARGET/VERSION/, which the driver searches when the
#   configured --with-as/--with-ld path is gone
#   crtl's headers in crtl-include/, which a specs file in
#   lib/gcc/TARGET/VERSION/ adds as -idirafter (the place of the native
#   system header directory) to every preprocessing gcc and g++ do
# and DESTDIR/usr/bin/gcc, g++, cc and c++ as symlinks to LIBDIR/bin.
# G47 (default GTOP/../g47): the 4.7.4 work directory with pxxbin and
# crtl-include. The compilers still call pxx by $PXX or `pxx` on PATH.
set -eu
GT=$(cd "${1:?usage: install.sh GTOP DESTDIR}" && pwd -P)
D=${2:?usage: install.sh GTOP DESTDIR}
L=${LIBDIR:-/usr/lib/gcc-ladder}
G47=$(cd "${G47:-$GT/../g47}" && pwd -P)
T=$D$L
P=$GT/prefix
[ -x "$P/bin/gcc" ] || { echo "install: no gcc in $P" >&2; exit 1; }
tgt=$("$P/bin/gcc" -dumpmachine)
ver=$("$P/bin/gcc" -dumpversion)
mkdir -p "$T"
cp -Rp "$P/." "$T/"
rm -rf "$T/pxxbin" "$T/crtl-include"
cp -Rp "$G47/pxxbin" "$T/pxxbin"
cp -Rp "$G47/crtl-include" "$T/crtl-include"
X=$T/libexec/gcc/$tgt/$ver
mkdir -p "$X"
for f in as ld pxxrt-anchor.o pxxrt-anchor-ts.o; do cp -p "$G47/pxxbin/$f" "$X/$f"; done
# the specs file: gcc's own, with crtl's headers after everything else
S=$T/lib/gcc/$tgt/$ver/specs
"$P/bin/gcc" -dumpspecs | awk -v inc="$L/crtl-include" '
  { print }
  /^\*cpp_unique_options:$/ { getline; print $0 " %{!nostdinc:-idirafter " inc "}"; }' > "$S.new"
grep -q -- "-idirafter $L/crtl-include" "$S.new" || { echo "install: no cpp_unique_options in gcc's specs" >&2; exit 1; }
mv "$S.new" "$S"
mkdir -p "$D/usr/bin"
for c in gcc g++; do ln -sf "$L/bin/$c" "$D/usr/bin/$c"; done
ln -sf "$L/bin/gcc" "$D/usr/bin/cc"
ln -sf "$L/bin/g++" "$D/usr/bin/c++"
echo "install: gcc $ver ($tgt) in $T, links in $D/usr/bin"
