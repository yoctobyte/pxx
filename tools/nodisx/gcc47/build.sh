#!/bin/sh
# tools/nodisx/gcc47/build.sh CC-MODE WORK [JOBS]
#
# Build gcc 4.7.4 (the last gcc written in C) for x86_64-linux, C only, one
# stage (--disable-bootstrap), with gmp/mpfr/mpc in-tree.
#   CC-MODE gcc : the host gcc compiles it (the reference)
#   CC-MODE pxx : pxx compiles every C file of the host programs (cc1, xgcc,
#                 the gen* generators, gmp/mpfr/mpc, libiberty, libcpp, ...)
#                 through pxxcc.py; $PXX names the compiler.
# libgcc is then built by the new xgcc, as in any gcc build.
# WORK gets dl/ (the tarballs, fetched if missing and checked against
# SHA256), src/, build/ and prefix/. At the end the new gcc compiles and runs
# smoke.c; the line it prints is compared with smoke.expected.
#
# Why a step is there:
# - linux-unwind.h: glibc 2.26 removed `struct ucontext`; ucontext_t is the name.
# - CFLAGS -std=gnu89 -fcommon -fpermissive (gcc mode): gcc 15 defaults to C23
#   and makes implicit declarations and K&R leftovers errors; gcc 4.7 is gnu89.
# - MAKEINFO=true: the tarball carries the .info files; no texinfo needed.
# Ticket: devdocs/progress/working/feature-nodisx-gcc-4-7-4-built-by-pxx.md
set -e
MODE=$1; WORK=$2; JOBS=${3:-2}
[ "$MODE" = gcc ] || [ "$MODE" = pxx ] || { echo "usage: build.sh gcc|pxx WORK [JOBS]" >&2; exit 2; }
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$WORK/dl"
WORK=$(cd "$WORK" && pwd)
cd "$WORK/dl"
for f in gcc/gcc-4.7.4/gcc-4.7.4.tar.bz2 gmp/gmp-4.3.2.tar.bz2 mpfr/mpfr-2.4.2.tar.bz2 mpc/mpc-0.8.1.tar.gz; do
  b=$(basename $f)
  [ -f "$b" ] || curl -sfLO "https://ftp.gnu.org/gnu/$f" || curl -sfLO "https://gcc.gnu.org/pub/gcc/infrastructure/$b"
done
sha256sum -c "$HERE/SHA256"
cd "$WORK"
if [ ! -d src/gcc-4.7.4 ]; then
  mkdir -p src && cd src
  tar -xjf ../dl/gcc-4.7.4.tar.bz2
  cd gcc-4.7.4
  tar -xjf ../../dl/gmp-4.3.2.tar.bz2 && mv gmp-4.3.2 gmp
  tar -xjf ../../dl/mpfr-2.4.2.tar.bz2 && mv mpfr-2.4.2 mpfr
  tar -xzf ../../dl/mpc-0.8.1.tar.gz && mv mpc-0.8.1 mpc
  sed -i 's/struct ucontext \*uc_/ucontext_t *uc_/; s/^\tstruct ucontext uc;/\tucontext_t uc;/' libgcc/config/i386/linux-unwind.h
  cd "$WORK"
fi
mkdir -p build prefix
# pxx: libcpp's SSE2/SSE4.2 line scanner is GCC vector types and
# __builtin_ia32_* (lex.c, under GCC_VERSION >= 4005); pxx takes the portable
# search_line_acc_char instead. Idempotent: the pattern is gone once applied.
[ "$MODE" = pxx ] && sed -i 's/^#if (GCC_VERSION >= 4005) && (defined(__i386__) || defined(__x86_64__))/#if 0 \&\& (GCC_VERSION >= 4005) \&\& (defined(__i386__) || defined(__x86_64__))/' "$WORK/src/gcc-4.7.4/libcpp/lex.c"
# libstdc++: crtl is not glibc (no __GLIBC_PREREQ) and has no gets: the
# glibc >= 2.15 arm of os_defines.h, which drops the gets declaration
[ "$MODE" = pxx ] && sed -i 's/^#if __GLIBC_PREREQ(2,15) \&\& defined(_GNU_SOURCE)$/#if 1/' "$WORK/src/gcc-4.7.4/libstdc++-v3/config/os/gnu-linux/os_defines.h"
# and libstdc++'s generic os model (ctype through <ctype.h>), not
# gnu-linux's, which reads glibc's ctype tables (_ISalpha, __ctype_toupper)
[ "$MODE" = pxx ] && sed -i 's|^      os_include_dir="os/gnu-linux"$|      os_include_dir="os/generic"|' "$WORK/src/gcc-4.7.4/libstdc++-v3/configure.host"
GFLAGS="-O1 -std=gnu89 -fcommon -fpermissive -w"
if [ "$MODE" = pxx ]; then
  gcc -std=gnu89 -dM -E - </dev/null | sed 's/^#define \([A-Za-z0-9_]*\).*/#undef \1\n&/' > "$WORK/predefh.h"
  printf '#!/bin/sh\nexec python3 -I %s "$@"\n' "$HERE/pxxcc.py" > "$WORK/pxx-cc"
  chmod +x "$WORK/pxx-cc"
  export PXXGCC_PREDEF="$WORK/predefh.h" CC_REAL="gcc $GFLAGS" PXXGCC_STD=gnu89
  # configure probes link against the host glibc, which has obstack_vprintf;
  # crtl does not (nor the on-site target). gmp's obstack printf is unused by
  # gcc, so gmp is told the function is not there.
  export ac_cv_func_obstack_vprintf=no
  # GCC47_LINK=pxx: the host programs are linked by `pxx --link` too, the
  # on-site form's link (pxxcc.py link_by_pxx); conftest links stay gcc's
  [ "${GCC47_LINK:-}" = pxx ] && export PXXGCC_LINK=pxx
  # GCC47_PROBES=pxx (implies the link): configure's own compiles, links and
  # -E go to pxx as well, against crtl's headers only, as on site
  if [ "${GCC47_PROBES:-}" = pxx ]; then
    # PXXGCC_CMDLOG: pxxlog/cmds.txt lists every compile and link for an
    # on-site replay (record.sh)
    export PXXGCC_LINK=pxx PXXGCC_PROBES=pxx PXXGCC_NOHOST=1 GCC47_LINK=pxx PXXGCC_CMDLOG=1
    unset ac_cv_func_obstack_vprintf
    # and ar/ranlib built by pxx (tools/nodisx/ar), first on PATH, instead
    # of binutils': every archive of the build is made by it
    mkdir -p "$WORK/pxxbin"
    "$PXX" "$HERE/../ar/ar.c" "$WORK/pxxbin/ar" > "$WORK/pxxbin/ar.log" 2>&1 || { cat "$WORK/pxxbin/ar.log"; exit 1; }
    ln -sf ar "$WORK/pxxbin/ranlib"
    # and the assembler the new gcc calls (libgcc is built with it): pxx's
    # gas front end behind `as` (as.sh)
    cp "$HERE/as.sh" "$WORK/pxxbin/as" && chmod +x "$WORK/pxxbin/as"
    # and the linker it calls: `pxx --link` behind `ld` (ld.sh), crtl as the
    # C library of every program the new gcc links, through the runtime
    # anchor object
    cp "$HERE/ld.sh" "$WORK/pxxbin/ld" && chmod +x "$WORK/pxxbin/ld"
    "$PXX" --emit-obj --shared-runtime "$HERE/pxxrt-anchor.c" "$WORK/pxxbin/pxxrt-anchor.o" \
      > "$WORK/pxxbin/anchor.log" 2>&1 || { cat "$WORK/pxxbin/anchor.log"; exit 1; }
    "$PXX" --emit-obj --shared-runtime --threadsafe "$HERE/pxxrt-anchor.c" "$WORK/pxxbin/pxxrt-anchor-ts.o" \
      > "$WORK/pxxbin/anchor.log" 2>&1 || { cat "$WORK/pxxbin/anchor.log"; exit 1; }
    # and crtl's headers as the new gcc's system headers (libgcc is compiled
    # against them, as are its programs); a copy, so the installed gcc does
    # not name the checkout's path
    rm -rf "$WORK/crtl-include" && cp -r "${PXX_HOME:-$HERE/../../..}/lib/crtl/include" "$WORK/crtl-include"
    # and adjusted for g++ the way fixincludes adjusts a libc (crtl-cxx-fix.sh)
    sh "$HERE/crtl-cxx-fix.sh" "$WORK/crtl-include"
    export PATH="$WORK/pxxbin:$PATH" AR="$WORK/pxxbin/ar" RANLIB="$WORK/pxxbin/ranlib"
    ASOPT="--with-as=$WORK/pxxbin/as --with-ld=$WORK/pxxbin/ld --with-native-system-header-dir=$WORK/crtl-include"
  fi
  CCX="$WORK/pxx-cc"
else
  CCX="gcc $GFLAGS"
fi
cd build
# configure with the compiler that builds: gcc's make re-invokes itself
# without CC on its command line, so the host directories (libiberty, libcpp,
# gmp, mpfr, mpc, gcc/) use the CC configure recorded. Configured with gcc,
# they were built by gcc while only the build-machine programs went through
# pxx (found by frank-user on gcc 15). The wrapper hands conftest probes and
# links to gcc, so configure's answers stay gcc's.
mkdir -p "$WORK/pxxlog"
export PXXGCC_LOG="$WORK/pxxlog" PXXGCC_TOP="$WORK"
# the host's zlib, except when pxx links: there is no libz.a for it, and on
# site no zlib at all, so gcc's bundled one is built (by pxx) and linked
ZLIBOPT=--with-system-zlib
ASOPT=${ASOPT:-}
# GCC47_LANGS=c,c++: g++ too (cc1plus by pxx, libstdc++-v3 by the new g++);
# the C library is crtl, so libstdc++ takes the generic locale model, no
# threads and no precompiled headers
LANGS=${GCC47_LANGS:-c}
# --enable-initfini-array: static constructors go in .init_array, which
# pxx --link runs; gcc 4.7's default .ctors is crtbegin's to walk, and ld.sh
# drops crtbegin. Set for C too, so both builds' libgcc agree.
CXXOPT=--enable-initfini-array
case $LANGS in *c++*) CXXOPT="$CXXOPT --enable-clocale=generic --enable-threads=single --disable-libstdcxx-pch --disable-libstdcxx-verbose" ;; esac
[ "${GCC47_LINK:-}" = pxx ] && ZLIBOPT=
[ -f Makefile ] || CC="$CCX" CC_FOR_BUILD="$CCX" ../src/gcc-4.7.4/configure --prefix="$WORK/prefix" \
  --enable-languages=$LANGS --disable-bootstrap --disable-multilib --disable-nls \
  --disable-libgomp --disable-libquadmath --disable-libssp --disable-libmudflap \
  --disable-libitm --disable-lto --disable-shared $ZLIBOPT $ASOPT $CXXOPT > "$WORK/configure.log" 2>&1
make -j"$JOBS" MAKEINFO=true CC="$CCX" CC_FOR_BUILD="$CCX" > "$WORK/make.log" 2>&1 || { tail -40 "$WORK/make.log"; exit 1; }
make MAKEINFO=true CC="$CCX" CC_FOR_BUILD="$CCX" install > "$WORK/install.log" 2>&1 || { tail -20 "$WORK/install.log"; exit 1; }
if [ "$MODE" = pxx ]; then
  # the guard: a host compile by plain gcc means this is not a pxx-built gcc
  # (the new xgcc compiling libgcc is expected and does not match)
  byp=$(grep -cE '^(libtool: compile: +)?gcc .* -c ' "$WORK/make.log" || true)
  echo "pxx compiles: $(wc -l < "$WORK/pxxlog/ok.txt" 2>/dev/null || echo 0), bypassed to gcc: $byp"
  # PXXGCC_FALLBACK=1 lets gcc compile what pxx refused, to list every
  # failure in one run: such a build is never a PASS
  nfail=0
  [ -f "$WORK/pxxlog/fail.txt" ] && nfail=$(wc -l < "$WORK/pxxlog/fail.txt")
  [ "$nfail" = 0 ] || { echo "pxx failures (gcc fallback): $nfail"; cut -f1,4 "$WORK/pxxlog/fail.txt"; echo "gcc47 pxx: FAIL (fallback)"; exit 1; }
  [ "$byp" = 0 ] || { grep -E '^(libtool: compile: +)?gcc .* -c ' "$WORK/make.log" | head -5; echo "gcc47 pxx: FAIL (compiles bypassed pxx)"; exit 1; }
  if [ "${GCC47_LINK:-}" = pxx ]; then
    lk=$(grep -c '^pxx' "$WORK/pxxlog/links.txt" 2>/dev/null || true)
    lg=$(grep -vc '^pxx' "$WORK/pxxlog/links.txt" 2>/dev/null || true)
    echo "links by pxx: ${lk:-0}, by gcc: ${lg:-0}"
    grep -v '^pxx' "$WORK/pxxlog/links.txt" 2>/dev/null | head -20
  fi
fi
"$WORK/prefix/bin/gcc" -O2 -o "$WORK/smoke" "$HERE/smoke.c" -lm
got=$("$WORK/smoke")
want=$(cat "$HERE/smoke.expected")
echo "smoke: $got"
[ "$got" = "$want" ] || { echo "gcc47 $MODE: FAIL (want: $want)"; exit 1; }
case $LANGS in *c++*)
  "$WORK/prefix/bin/g++" -O2 -o "$WORK/smoke-cxx" "$HERE/smoke.cc"
  got=$("$WORK/smoke-cxx")
  want=$(cat "$HERE/smoke-cxx.expected")
  echo "smoke c++: $got"
  [ "$got" = "$want" ] || { echo "gcc47 $MODE: FAIL c++ (want: $want)"; exit 1; }
  "$WORK/prefix/bin/g++" -O2 -o "$WORK/smoke-eh" "$HERE/smoke-eh.cc"
  got=$("$WORK/smoke-eh")
  want=$(cat "$HERE/smoke-eh.expected")
  echo "smoke c++ exceptions: $got"
  [ "$got" = "$want" ] || { echo "gcc47 $MODE: FAIL c++ exceptions (want: $want)"; exit 1; } ;;
esac
echo "gcc47 $MODE: PASS"
