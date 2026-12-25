#!/bin/sh
# tools/nodisx/gcc15/from-gcc14.sh G47 G14 WORK [JOBS]
#
# The last rung of the ladder pxx -> 4.7.4 -> 4.8.5 -> 14.3 -> 15: build gcc
# 15.2.0 (C and C++) with the gcc and g++ 14.3 of a finished
# tools/nodisx/gcc14/build.sh work directory G14. pxx is still the assembler,
# the linker and the C library: G47's pxxbin (as.sh, ld.sh, ar) and
# crtl-include. Configure flags as gcc14/build.sh's; gmp/mpfr/mpc in-tree,
# SHA256's versions. At the end the new gcc and g++ compile and run this
# directory's smoke.c and smoke.cc and gcc47's smoke-eh.cc against their
# .expected.
#
# What gcc14/build.sh needed for 4.8.5 and this does not: the pinned GC
# parameters and insn-opinit.cc at -O0 (gcc 14's cc1plus has neither
# problem). What stays: configure.host os/generic (crtl has no glibc ctype
# masks), PXX and PXX_HOME exported for as.sh and ld.sh. The system headers
# are a fresh copy of crtl's, fixed up for C++ by gcc47/crtl-cxx-fix.sh.
# DL (default WORK/dl) may hold the tarballs; missing ones are fetched.
# Ticket: devdocs/progress/backlog/feature-nodisx-gcc-15-built-by-gcc-14.md
set -e
U="usage: from-gcc14.sh G47-WORK G14-WORK WORK [JOBS]"
G47=${1:?$U}; G14=${2:?$U}; WORK=${3:?$U}; JOBS=${4:-2}
HERE=$(cd "$(dirname "$0")" && pwd)
G47=$(cd "$G47" && pwd); G14=$(cd "$G14" && pwd)
[ -x "$G14/prefix/bin/g++" ] || { echo "gcc15: no g++ in $G14/prefix" >&2; exit 2; }
"$G14/prefix/bin/g++" --version | head -1 | grep -q ' 14\.' || { echo "gcc15: $G14/prefix/bin/g++ is not 14" >&2; exit 2; }
[ -x "$G47/pxxbin/as" ] && [ -x "$G47/pxxbin/ld" ] || { echo "gcc15: no pxxbin in $G47" >&2; exit 2; }
export PXX=${PXX:?set PXX to the pxx compiler} PXX_HOME=${PXX_HOME:-$(cd "$HERE/../../.." && pwd)}
mkdir -p "$WORK"
WORK=$(cd "$WORK" && pwd)
# the system headers: crtl's include/ as it is now, with gcc47's C++ fix-ups,
# not G47's copy (crtl as it was when gcc47 was built: its stdlib.h declared
# bsearch's base non-const, and gcc 15's i386-expand.cc searches a const table)
rm -rf "$WORK/crtl-include"
cp -R "$PXX_HOME/lib/crtl/include" "$WORK/crtl-include"
sh "$HERE/../gcc47/crtl-cxx-fix.sh" "$WORK/crtl-include"
DL=${DL:-$WORK/dl}
mkdir -p "$DL"
cd "$DL"
for f in gcc/gcc-15.2.0/gcc-15.2.0.tar.xz gmp/gmp-6.2.1.tar.bz2 mpfr/mpfr-4.1.0.tar.bz2 mpc/mpc-1.2.1.tar.gz; do
  [ -f "$(basename $f)" ] || curl -sfLO "https://ftp.gnu.org/gnu/$f"
done
sha256sum -c "$HERE/SHA256"
cd "$WORK"
if [ ! -f src/unpacked ]; then
  mkdir -p src && cd src
  tar -xJf "$DL/gcc-15.2.0.tar.xz"
  cd gcc-15.2.0
  for d in gmp-6.2.1.tar.bz2 mpfr-4.1.0.tar.bz2 mpc-1.2.1.tar.gz; do tar -xf "$DL/$d"; done
  ln -s gmp-6.2.1 gmp; ln -s mpfr-4.1.0 mpfr; ln -s mpc-1.2.1 mpc
  touch "$WORK/src/unpacked"
  cd "$WORK"
fi
CH="$WORK/src/gcc-15.2.0/libstdc++-v3/configure.host"
sed -i 's|^\( *\)os_include_dir="os/gnu-linux"$|\1os_include_dir="os/generic"|' "$CH"
! grep -q 'os_include_dir="os/gnu-linux"' "$CH" || { echo "gcc15: configure.host not patched" >&2; exit 1; }
# the 14.3 compilers first, then pxx's as/ld/ar
# LOWMEM_TIME=FILE: every compile's peak memory, one line each (maxrss kB,
# seconds, arguments), as gcc48/gcc14 (feature-nodisx-gcc-ladder-every-rung-within-8-gb)
WRAP=
if [ -n "$LOWMEM_TIME" ]; then
  mkdir -p "$WORK/wrap"
  for c in gcc g++; do
    printf '#!/bin/sh\nexec /usr/bin/time -a -o "%s" -f "%%M %%e %%C" "%s/prefix/bin/%s" "$@"\n' "$LOWMEM_TIME" "$G14" "$c" > "$WORK/wrap/$c"
    chmod +x "$WORK/wrap/$c"
  done
  WRAP="$WORK/wrap:"
fi
# HOSTPATH: the tools after the compilers (sh, make, sed, awk, tar, ...);
# default the host's. A Rainyday userland's bin directories test the rung
# with what Nodisx has on site (feature-nodisx-gcc-ladder-on-rainyday-userland).
export PATH="$WRAP$G47/pxxbin:$G14/prefix/bin:${HOSTPATH:-/usr/bin:/bin}" AR="$G47/pxxbin/ar" RANLIB="$G47/pxxbin/ranlib"
mkdir -p build prefix
cd build
[ -f Makefile ] || CC=gcc CXX=g++ ../src/gcc-15.2.0/configure --prefix="$WORK/prefix" \
  --enable-languages=c,c++ --disable-bootstrap --disable-multilib --disable-nls --without-isl \
  --disable-lto --disable-plugin --disable-libcc1 --disable-shared --disable-libsanitizer --disable-libgomp \
  --disable-libquadmath --disable-libssp --disable-libvtv --disable-libitm --disable-libatomic \
  --with-as="$G47/pxxbin/as" --with-ld="$G47/pxxbin/ld" \
  --with-native-system-header-dir="$WORK/crtl-include" \
  --enable-initfini-array --enable-clocale=generic --enable-threads=single \
  --disable-libstdcxx-pch --disable-libstdcxx-verbose > "$WORK/configure.log" 2>&1 \
  || { tail -30 "$WORK/configure.log"; exit 1; }
make -j"$JOBS" MAKEINFO=true > "$WORK/make.log" 2>&1 || { tail -40 "$WORK/make.log"; exit 1; }
make MAKEINFO=true install > "$WORK/install.log" 2>&1 || { tail -20 "$WORK/install.log"; exit 1; }
"$WORK/prefix/bin/gcc" --version | head -1
for t in "$HERE/smoke.c:$HERE/smoke.c.expected:gcc" "$HERE/smoke.cc:$HERE/smoke.cc.expected:g++" \
         "$HERE/../gcc47/smoke-eh.cc:$HERE/../gcc47/smoke-eh.expected:g++"; do
  src=${t%%:*}; rest=${t#*:}; exp=${rest%%:*}; cc=${rest#*:}
  out=$WORK/$(basename "$src").bin
  lib=; [ "$cc" = gcc ] && lib=-lm
  "$WORK/prefix/bin/$cc" -O2 -o "$out" "$src" $lib
  got=$("$out")
  want=$(cat "$exp")
  echo "$(basename "$src"): $got"
  [ "$got" = "$want" ] || { echo "gcc15: FAIL $(basename "$src") (want: $want)"; exit 1; }
done
echo "gcc15: PASS"
