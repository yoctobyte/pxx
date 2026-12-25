#!/bin/sh
# tools/nodisx/gcc48/build.sh G47 WORK [JOBS]
#
# Build gcc 4.8.5 (C and C++) with the pxx-built gcc and g++ 4.7.4 of a
# finished `tools/nodisx/gcc47/build.sh pxx` work directory G47 (built with
# GCC47_LANGS=c,c++ GCC47_PROBES=pxx). 4.8 is the first gcc written in C++,
# so this is the step that needs 4.7's g++. pxx is still the assembler, the
# linker and the C library: G47's pxxbin (as.sh, ld.sh, ar) and crtl-include.
# gmp/mpfr/mpc in-tree, the versions the 4.7 build used (4.8.5 accepts them).
# At the end the new gcc and g++ compile and run gcc47's smoke.c, smoke.cc
# and smoke-eh.cc, and each line is compared with its .expected.
#
# Why a step is there:
# - configure.host os/generic: libstdc++'s gnu-linux model reads glibc's
#   ctype masks (_ISalpha, ...) and __GLIBC_PREREQ; crtl defines neither, on
#   purpose. The generic model goes through <ctype.h>. As in gcc47.
# - --disable-libsanitizer --disable-libatomic: new in 4.8; both want the
#   glibc/kernel interfaces of a full Linux libc.
# - PXX and PXX_HOME exported: as.sh and ld.sh call pxx by those names.
# - JOBS: insn-recog.c and insn-output.c take several GB each in cc1plus
#   (devdocs/progress/backlog/perf-heap-large-blocks-first-fit-without-split-
#   or-coalesce.md); 4 jobs peaked at 19.5 GB.
# Ticket: devdocs/progress/working/feature-nodisx-gcc-4-8-5-built-by-pxx-gxx-4-7-4.md
set -e
G47=${1:?usage: build.sh G47-WORK WORK [JOBS]}; WORK=${2:?usage: build.sh G47-WORK WORK [JOBS]}; JOBS=${3:-2}
HERE=$(cd "$(dirname "$0")" && pwd)
G47=$(cd "$G47" && pwd)
[ -x "$G47/prefix/bin/g++" ] || { echo "gcc48: no g++ in $G47/prefix (gcc47 built with GCC47_LANGS=c,c++?)" >&2; exit 2; }
[ -x "$G47/pxxbin/as" ] && [ -x "$G47/pxxbin/ld" ] || { echo "gcc48: no pxxbin in $G47 (gcc47 built with GCC47_PROBES=pxx?)" >&2; exit 2; }
export PXX=${PXX:?set PXX to the pxx compiler} PXX_HOME=${PXX_HOME:-$(cd "$HERE/../../.." && pwd)}
mkdir -p "$WORK/dl"
WORK=$(cd "$WORK" && pwd)
cd "$WORK/dl"
for f in gcc/gcc-4.8.5/gcc-4.8.5.tar.bz2 gmp/gmp-4.3.2.tar.bz2 mpfr/mpfr-2.4.2.tar.bz2 mpc/mpc-0.8.1.tar.gz; do
  b=$(basename $f)
  [ -f "$b" ] || [ ! -f "$G47/dl/$b" ] || cp "$G47/dl/$b" .
  [ -f "$b" ] || curl -sfLO "https://ftp.gnu.org/gnu/$f" || curl -sfLO "https://gcc.gnu.org/pub/gcc/infrastructure/$b"
done
sha256sum -c "$HERE/SHA256"
cd "$WORK"
if [ ! -d src/gcc-4.8.5 ]; then
  mkdir -p src && cd src
  tar -xjf ../dl/gcc-4.8.5.tar.bz2
  cd gcc-4.8.5
  tar -xjf ../../dl/gmp-4.3.2.tar.bz2 && mv gmp-4.3.2 gmp
  tar -xjf ../../dl/mpfr-2.4.2.tar.bz2 && mv mpfr-2.4.2 mpfr
  tar -xzf ../../dl/mpc-0.8.1.tar.gz && mv mpc-0.8.1 mpc
  cd "$WORK"
fi
sed -i 's|^      os_include_dir="os/gnu-linux"$|      os_include_dir="os/generic"|' "$WORK/src/gcc-4.8.5/libstdc++-v3/configure.host"
# LOWMEM_O0: generated files compiled at -O0 -g0, so one job stays within
# 8 GB (feature-nodisx-gcc-ladder-every-rung-within-8-gb). 4.7.4's cc1plus
# takes ~11 GB on insn-recog.c and 14 GB on insn-emit.c at -O2 -g, several
# on insn-output.c (measured with LOWMEM_TIME, seven 2026-12-25). These
# files only make this compiler a little slower; it builds the next rung and
# nothing else. gcc's Makefile puts CXXFLAGS after the per-file flags, and
# the later -O wins. LOWMEM_O0= (empty) builds every file as gcc's defaults.
LOWMEM_O0=${LOWMEM_O0-insn-recog insn-output insn-opinit insn-emit}
mkdir -p "$WORK/wrap"
{
  echo '#!/bin/sh'
  echo 'case " $* " in'
  for f in $LOWMEM_O0; do echo "  *\"/$f.c \"*|*\" $f.c \"*) exec \"$G47/prefix/bin/g++\" \"\$@\" -O0 -g0 ;;"; done
  echo 'esac'
  echo "exec \"$G47/prefix/bin/g++\" \"\$@\""
} > "$WORK/wrap/g++.real"
chmod +x "$WORK/wrap/g++.real"
# LOWMEM_TIME=FILE: every compile's peak memory, one line each (maxrss kB,
# seconds, arguments), to see which files a memory limit has to cover
if [ -n "$LOWMEM_TIME" ]; then
  printf '#!/bin/sh\nexec /usr/bin/time -a -o "%s" -f "%%M %%e %%C" "%s/wrap/g++.real" "$@"\n' "$LOWMEM_TIME" "$WORK" > "$WORK/wrap/g++"
else
  cp "$WORK/wrap/g++.real" "$WORK/wrap/g++"
fi
chmod +x "$WORK/wrap/g++"
# the 4.7 compilers first, then pxx's as/ld/ar; nothing of the host's
# toolchain is needed past this point
# HOSTPATH: the tools after the compilers (sh, make, sed, awk, tar, ...);
# default the host's. A Rainyday userland's bin directories test the rung
# with what Nodisx has on site (feature-nodisx-gcc-ladder-on-rainyday-userland).
export PATH="$WORK/wrap:$G47/pxxbin:$G47/prefix/bin:${HOSTPATH:-/usr/bin:/bin}" AR="$G47/pxxbin/ar" RANLIB="$G47/pxxbin/ranlib"
mkdir -p build prefix
cd build
[ -f Makefile ] || CC=gcc CXX=g++ ../src/gcc-4.8.5/configure --prefix="$WORK/prefix" \
  --enable-languages=c,c++ --disable-bootstrap --disable-multilib --disable-nls \
  --disable-libgomp --disable-libquadmath --disable-libssp --disable-libmudflap \
  --disable-libitm --disable-libsanitizer --disable-libatomic --disable-lto --disable-shared \
  --with-as="$G47/pxxbin/as" --with-ld="$G47/pxxbin/ld" \
  --with-native-system-header-dir="$G47/crtl-include" \
  --enable-initfini-array --enable-clocale=generic --enable-threads=single \
  --disable-libstdcxx-pch --disable-libstdcxx-verbose > "$WORK/configure.log" 2>&1 \
  || { tail -30 "$WORK/configure.log"; exit 1; }
make -j"$JOBS" MAKEINFO=true > "$WORK/make.log" 2>&1 || { tail -40 "$WORK/make.log"; exit 1; }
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
  [ "$got" = "$want" ] || { echo "gcc48: FAIL $out (want: $want)"; exit 1; }
done
echo "gcc48: PASS"
