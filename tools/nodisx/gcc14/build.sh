#!/bin/sh
# tools/nodisx/gcc14/build.sh G47 G48 WORK [JOBS]
#
# Build gcc 14.3.0 (C and C++) with the gcc and g++ 4.8.5 of a finished
# tools/nodisx/gcc48/build.sh work directory G48. gcc 15 needs an ISO C++14
# compiler (gcc 5.4 or newer); gcc 14 is the last release that bootstraps with
# C++11, which 4.8.5 has. So the ladder is pxx -> 4.7.4 -> 4.8.5 -> 14.3 -> 15.
# pxx is still the assembler, the linker and the C library: G47's pxxbin (as.sh,
# ld.sh, ar) and crtl-include, as for gcc48. gmp/mpfr/mpc in-tree, gcc15's
# versions (gcc 14 accepts them). At the end the new gcc and g++ compile and run
# gcc47's smoke.c, smoke.cc and smoke-eh.cc against their .expected.
#
# Why a step is there:
# - configure.host os/generic: as in gcc47 and gcc48; crtl has no glibc ctype
#   masks and no __GLIBC_PREREQ, on purpose.
# - flags off: gcc15/build.sh's set (no lto/plugin/libcc1: they need shared
#   objects; no sanitizer/atomic/gomp/quadmath/ssp/vtv/itm: glibc/kernel
#   interfaces of a full Linux libc).
# - PXX and PXX_HOME exported: as.sh and ld.sh call pxx by those names.
# - CXXFLAGS pins 4.8.5's GC (ggc-min-expand=100, ggc-min-heapsize=131072, the
#   very values its heuristic computes on a big machine): with them its cc1plus
#   compiles gcc 14's insn-recog.cc in 3.8 GB, without them in 19 GB, and two
#   such jobs were OOM-killed at 32 GB. Why the computed defaults act
#   differently is open: bug-c-gcc-4-8-5-gc-defaults-use-five-times-the-memory.
# Ticket: devdocs/progress/backlog/feature-nodisx-gcc-14-built-by-gxx-4-8-5.md
set -e
U="usage: build.sh G47-WORK G48-WORK WORK [JOBS]"
G47=${1:?$U}; G48=${2:?$U}; WORK=${3:?$U}; JOBS=${4:-2}
HERE=$(cd "$(dirname "$0")" && pwd)
G47=$(cd "$G47" && pwd); G48=$(cd "$G48" && pwd)
[ -x "$G48/prefix/bin/g++" ] || { echo "gcc14: no g++ in $G48/prefix" >&2; exit 2; }
"$G48/prefix/bin/g++" --version | head -1 | grep -q ' 4\.8\.' || { echo "gcc14: $G48/prefix/bin/g++ is not 4.8" >&2; exit 2; }
[ -x "$G47/pxxbin/as" ] && [ -x "$G47/pxxbin/ld" ] || { echo "gcc14: no pxxbin in $G47 (gcc47 built with GCC47_PROBES=pxx?)" >&2; exit 2; }
export PXX=${PXX:?set PXX to the pxx compiler} PXX_HOME=${PXX_HOME:-$(cd "$HERE/../../.." && pwd)}
# G47's crtl-include is crtl's include/ as it was when gcc47 was built, and
# every gcc on the ladder takes its system headers from there. Headers crtl
# gained since (<syscall.h>, for libstdc++'s atomic_wait.h) are added; -n
# keeps the ones there, which crtl-cxx-fix.sh has edited.
cp -Rn "$PXX_HOME/lib/crtl/include/." "$G47/crtl-include/"
mkdir -p "$WORK/dl"
WORK=$(cd "$WORK" && pwd)
cd "$WORK/dl"
for f in gcc/gcc-14.3.0/gcc-14.3.0.tar.xz gmp/gmp-6.2.1.tar.bz2 mpfr/mpfr-4.1.0.tar.bz2 mpc/mpc-1.2.1.tar.gz; do
  [ -f "$(basename $f)" ] || curl -sfLO "https://ftp.gnu.org/gnu/$f"
done
sha256sum -c "$HERE/SHA256"
cd "$WORK"
if [ ! -f src/unpacked ]; then
  mkdir -p src && cd src
  tar -xJf ../dl/gcc-14.3.0.tar.xz
  cd gcc-14.3.0
  for d in gmp-6.2.1.tar.bz2 mpfr-4.1.0.tar.bz2 mpc-1.2.1.tar.gz; do tar -xf ../../dl/$d; done
  ln -s gmp-6.2.1 gmp; ln -s mpfr-4.1.0 mpfr; ln -s mpc-1.2.1 mpc
  touch "$WORK/src/unpacked"
  cd "$WORK"
fi
CH="$WORK/src/gcc-14.3.0/libstdc++-v3/configure.host"
sed -i 's|^\( *\)os_include_dir="os/gnu-linux"$|\1os_include_dir="os/generic"|' "$CH"
! grep -q 'os_include_dir="os/gnu-linux"' "$CH" || { echo "gcc14: configure.host not patched" >&2; exit 1; }
# insn-opinit.cc is one huge initialiser function: 4.8.5's cc1plus takes over
# 25 GB on it at -O1 or -O2, and 240 MB / 10 s at -O0. It runs once, at
# startup, so it is compiled at -O0. gcc's Makefile puts CXXFLAGS after the
# per-file CFLAGS-$@, so the switch is a g++ in front of 4.8.5's that appends
# -O0 -g0 for that one file (the later -O wins).
mkdir -p "$WORK/wrap"
printf '#!/bin/sh\ncase " $* " in *insn-opinit.cc*) exec "%s/prefix/bin/g++" "$@" -O0 -g0 ;; esac\nexec "%s/prefix/bin/g++" "$@"\n' "$G48" "$G48" > "$WORK/wrap/g++"
chmod +x "$WORK/wrap/g++"
# the 4.8 compilers first, then pxx's as/ld/ar; nothing of the host's
# toolchain is needed past this point
export PATH="$WORK/wrap:$G47/pxxbin:$G48/prefix/bin:/usr/bin:/bin" AR="$G47/pxxbin/ar" RANLIB="$G47/pxxbin/ranlib"
mkdir -p build prefix
cd build
[ -f Makefile ] || CC=gcc CXX=g++ ../src/gcc-14.3.0/configure --prefix="$WORK/prefix" \
  --enable-languages=c,c++ --disable-bootstrap --disable-multilib --disable-nls --without-isl \
  --disable-lto --disable-plugin --disable-libcc1 --disable-shared --disable-libsanitizer --disable-libgomp \
  --disable-libquadmath --disable-libssp --disable-libvtv --disable-libitm --disable-libatomic \
  --with-as="$G47/pxxbin/as" --with-ld="$G47/pxxbin/ld" \
  --with-native-system-header-dir="$G47/crtl-include" \
  --enable-initfini-array --enable-clocale=generic --enable-threads=single \
  --disable-libstdcxx-pch --disable-libstdcxx-verbose > "$WORK/configure.log" 2>&1 \
  || { tail -30 "$WORK/configure.log"; exit 1; }
make -j"$JOBS" MAKEINFO=true CXXFLAGS="-g -O2 --param ggc-min-expand=100 --param ggc-min-heapsize=131072" > "$WORK/make.log" 2>&1 || { tail -40 "$WORK/make.log"; exit 1; }
make MAKEINFO=true install > "$WORK/install.log" 2>&1 || { tail -20 "$WORK/install.log"; exit 1; }
"$WORK/prefix/bin/gcc" --version | head -1
S=$HERE/../gcc47
for t in smoke.c:smoke:gcc smoke.cc:smoke-cxx:g++ smoke-eh.cc:smoke-eh:g++; do
  src=${t%%:*}; rest=${t#*:}; out=${rest%%:*}; cc=${rest#*:}
  lib=; [ "$cc" = gcc ] && lib=-lm
  "$WORK/prefix/bin/$cc" -O2 -o "$WORK/$out" "$S/$src" $lib
  got=$("$WORK/$out")
  want=$(cat "$S/$out.expected")
  echo "$out: $got"
  [ "$got" = "$want" ] || { echo "gcc14: FAIL $out (want: $want)"; exit 1; }
done
echo "gcc14: PASS"
