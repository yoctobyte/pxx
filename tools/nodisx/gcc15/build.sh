#!/bin/sh
# tools/nodisx/gcc15/build.sh gcc|pxx|census WORK [JOBS]
#
# Build gcc 15.2.0 (C and C++) for x86_64-linux with its own configure and
# make, one stage (--disable-bootstrap), gmp/mpfr/mpc in-tree.
#   gcc    : the host gcc compiles it (the reference)
#   pxx    : pxx compiles every C and C++ file of the host programs through
#            ../gcc47/pxxcc.py; any failure fails the build (make -k: all are listed)
#   census : as pxx, but a file pxx fails on is logged and compiled by gcc, so
#            one run lists all failures. Reported as CENSUS, never as PASS.
# $PXX names the compiler. The new xgcc/xg++ then build libgcc and libstdc++,
# and the installed gcc and g++ compile and run smoke.c and smoke.cc.
# WORK gets dl/ (tarballs, fetched if missing), src/, build-MODE/, log-MODE/.
#
# - -std=gnu17 for C: gmp 6.2.1's configure probes are not C23.
# - PXXGCC_GLIBC: see pxxcc.py. Without it genhooks passed pxx's FILE to
#   glibc's fscanf and crashed.
# - configure gets the wrappers, not only make: `make all` calls itself without
#   CC and CXX and clears MAKEOVERRIDES, so every host file (gcc itself
#   included) was silently compiled by the gcc configure had recorded.
#   bypassed() below fails the build if that ever happens again.
# - pxx has no vector types (feature-c-gnu-vector-types): libcpp's SSE line
#   search and libiberty's SHA-NI sha1 are turned off, their portable C is used.
# - mpfr is configured without _Float128 and _Decimal64: its probes ask gcc,
#   which has both; pxx's C does not (feature-c-floatn-type-names). Only mpfr:
#   the same switches given to gcc would change the gcc being built.
# - mpc_get_dc and mpc_get_ldc (mpc/src/get_x.c) return a C complex number; pxx
#   has no complex arithmetic (feature-c-imaginary-constants), and gcc does not
#   call them: compiled out.
# - --disable-lto/-plugin/-libcc1: they need shared objects (-fPIC) from pxx.
set -e
MODE=$1; WORK=$2; JOBS=${3:-2}
case $MODE in gcc|pxx|census) ;; *) echo "usage: build.sh gcc|pxx|census WORK [JOBS]" >&2; exit 2 ;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
# pxxcc.py reads PXX_HOME for every C++ file (the predefines header under
# tools/cxx), as gcc14/build.sh exports it: without it libcpp died on a KeyError
export PXX_HOME=${PXX_HOME:-$(cd "$HERE/../../.." && pwd)}
mkdir -p "$WORK/dl"
WORK=$(cd "$WORK" && pwd)
cd "$WORK/dl"
for f in gcc/gcc-15.2.0/gcc-15.2.0.tar.xz gmp/gmp-6.2.1.tar.bz2 mpfr/mpfr-4.1.0.tar.bz2 mpc/mpc-1.2.1.tar.gz; do
  [ -f "$(basename $f)" ] || curl -sfLO "https://ftp.gnu.org/gnu/$f"
done
sha256sum -c "$HERE/SHA256"
if [ ! -f "$WORK/src/unpacked" ]; then
  mkdir -p "$WORK/src" && cd "$WORK/src"
  tar -xJf ../dl/gcc-15.2.0.tar.xz
  cd gcc-15.2.0
  for d in gmp-6.2.1.tar.bz2 mpfr-4.1.0.tar.bz2 mpc-1.2.1.tar.gz; do tar -xf ../../dl/$d; done
  ln -s gmp-6.2.1 gmp; ln -s mpfr-4.1.0 mpfr; ln -s mpc-1.2.1 mpc
  touch "$WORK/src/unpacked"
fi
B="$WORK/build-$MODE"; L="$WORK/log-$MODE"; P="$WORK/prefix-$MODE"
[ ! -e "$B" ] || { echo "build.sh: $B exists; a run needs a clean one" >&2; exit 2; }
mkdir -p "$B" "$L" "$P"
export CC_REAL="gcc -std=gnu17 -w" CXX_REAL="g++ -std=gnu++17 -w" PXXGCC_TOP="$WORK"
CCX=$CC_REAL; CXXX=$CXX_REAL
if [ "$MODE" != gcc ]; then
  gcc -std=gnu17 -dM -E - </dev/null | sed 's/^#define \([A-Za-z0-9_]*\).*/#undef \1\n&/' > "$L/predefh.h"
  sed -i 's/^#if (GCC_VERSION >= 4005) \&\& (__GNUC__ >= 5/#if !defined(PXX_NO_VECTORS) \&\& (GCC_VERSION >= 4005) \&\& (__GNUC__ >= 5/' "$WORK/src/gcc-15.2.0/libcpp/lex.cc"
  grep -q 'defined(PXX_NO_VECTORS)' "$WORK/src/gcc-15.2.0/libcpp/lex.cc" || { echo "build.sh: lex.cc not patched" >&2; exit 1; }
  sed -i 's/^#if\(def\| defined(\) *HAVE_X86_SHA1_HW_SUPPORT)*/#if defined(HAVE_X86_SHA1_HW_SUPPORT) \&\& !defined(PXX_NO_VECTORS)/' "$WORK/src/gcc-15.2.0/libiberty/sha1.c"
  sed -i 's/^#ifdef HAVE_COMPLEX_H/#if defined(HAVE_COMPLEX_H) \&\& !defined(PXX_NO_VECTORS)/' "$WORK/src/gcc-15.2.0/mpc/src/get_x.c"
  C15="$WORK/src/gcc-15.2.0/configure"
  grep -q "mpfr_configure_flags='--disable-float128" "$C15" ||
    sed -i "s/^  extra_mpfr_configure_flags='/&--disable-float128 --disable-decimal-float /" "$C15"
  grep -q "mpfr_configure_flags='--disable-float128" "$C15" || { echo "build.sh: mpfr flags not set" >&2; exit 1; }
  export PXXGCC_GLIBC=1 PXXGCC_PREDEF="$L/predefh.h" PXXGCC_LOG="$L"
  [ "$MODE" = census ] && export PXXGCC_FALLBACK=1
  : > "$L/ok.txt"; : > "$L/fail.txt"
  for l in cc cxx; do
    printf '#!/bin/sh\nexec python3 -I %s %s "$@"\n' "$HERE/../gcc47/pxxcc.py" $l > "$L/pxx-$l"; chmod +x "$L/pxx-$l"
  done
  CCX="$L/pxx-cc"; CXXX="$L/pxx-cxx"
fi
# compile commands in make.log that ran the host gcc directly
bypassed () { grep -E '^(libtool: compile: +|[[:space:]]*)(gcc|g\+\+|cc|c\+\+) ' "$L/make.log" | grep -E ' -c ' | grep -vE ' -E |\.(S|s|asm)( |$)|conftest'; }
report () {
  [ "$MODE" = gcc ] || echo "pxx compiled $(wc -l < "$L/ok.txt") files, failed on $(wc -l < "$L/fail.txt")"
  [ "$MODE" = gcc ] || cut -f1-4 "$L/fail.txt" | cut -c1-260
}
cd "$B"
CC=$CCX CXX=$CXXX ../src/gcc-15.2.0/configure --prefix="$P" \
  --enable-languages=c,c++ --disable-bootstrap --disable-multilib --disable-nls --without-isl \
  --disable-lto --disable-plugin --disable-libcc1 --disable-shared --disable-libsanitizer --disable-libgomp \
  --disable-libquadmath --disable-libssp --disable-libvtv --disable-libitm --disable-libatomic \
  > "$L/configure.log" 2>&1 || { tail -20 "$L/configure.log"; exit 1; }
K=; [ "$MODE" = pxx ] && K=-k
set -- MAKEINFO=true CC="$CCX" CXX="$CXXX" CC_FOR_BUILD="$CCX" CXX_FOR_BUILD="$CXXX"
make $K -j"$JOBS" "$@" > "$L/make.log" 2>&1 || { report; grep -nE '\*\*\*|rror:' "$L/make.log" | tail -30; echo "gcc15 $MODE: FAIL (make)"; exit 1; }
make "$@" install > "$L/install.log" 2>&1 || { report; tail -20 "$L/install.log"; echo "gcc15 $MODE: FAIL (install)"; exit 1; }
report
if [ "$MODE" != gcc ] && [ "$(bypassed | wc -l)" != 0 ]; then
  bypassed | cut -c1-200 | head -5
  echo "gcc15 $MODE: FAIL ($(bypassed | wc -l) files compiled without going through pxxcc.py)"; exit 1
fi
bad=0
for t in "c gcc" "cc g++"; do
  set -- $t
  for o in -O0 -O2; do
    if "$P/bin/$2" $o -o "$L/smoke" "$HERE/smoke.$1" -lm && "$L/smoke" > "$L/smoke.out" && diff "$HERE/smoke.$1.expected" "$L/smoke.out"
    then echo "smoke.$1 $o ok"; else echo "smoke.$1 $o FAIL"; bad=1; fi
  done
done
[ $bad = 0 ] || { echo "gcc15 $MODE: FAIL (smoke)"; exit 1; }
if [ "$MODE" = census ] && [ -s "$L/fail.txt" ]; then echo "gcc15 census: CENSUS complete, gcc compiled the files listed"; exit 3; fi
echo "gcc15 $MODE: PASS"
