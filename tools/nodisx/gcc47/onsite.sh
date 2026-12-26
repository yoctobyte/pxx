#!/bin/sh
# onsite.sh WORK: build gcc 4.7.4 (C, and C++ if recorded) from the recipe
# with only pxx, a POSIX shell and toybox-level tools (bzcat, zcat, tar, sed, sha256sum, cp, grep).
# No host gcc, no make, no configure, no binutils: what configure and make
# decided on the build host travels in the recipe (record.sh, record.py):
#   units     every pxx compile of the host programs and their libraries
#   archives  every archive the links read, its members in order
#   links     cc1, xgcc, cpp, collect2, ... by `pxx --link`
#   libgcc    the NEW gcc's compiles of the target libraries (libgcc, the crt
#             objects; with C++ libsupc++ and libstdc++), and their
#             archives (its as is pxx's gas front end, as.sh)
#   install   each installed file and the build file it is
#   gen.tar   what gcc's generators and configure wrote (insn-*.c, tm.h,
#             config.h, ...), with @W@ for the work directory
# @W@ becomes WORK here, so the prefix, the -B paths, --with-as/--with-ld
# and the crtl header directory configure baked in all name this tree.
#
#   DL=/iso/dl PXX=pxx PXX_HOME=/iso/pxx sh /iso/recipe/gcc47/onsite.sh /tmp/gcc47
#
# DL: the four tarballs of SHA256. PXX: the compiler (default `pxx`).
# PXX_HOME: pxx's tree (crtl's headers are copied from lib/crtl/include).
# JOBS: parallel compiles (default 2). Exit 0 only if the installed gcc
# compiles, assembles and links smoke.c into a program printing
# smoke.expected. Ticket: feature-nodisx-gcc-4-7-4-built-by-pxx.
set -eu
R=${RECIPE:-$(cd "$(dirname "$0")" && pwd)}
DL=${DL:?set DL to the directory with the tarballs}
PXX=${PXX:-pxx}
PXX_HOME=${PXX_HOME:?set PXX_HOME to the pxx tree}
JOBS=${JOBS:-2}
mkdir -p "${1:?usage: onsite.sh WORK}"
W=$(cd "$1" && pwd)
export PXX PXX_HOME

say() { echo "onsite: $*"; }

# the sources, as build.sh lays them out
(cd "$DL" && sha256sum -c "$R/SHA256" > /dev/null) || { say "checksum mismatch"; exit 1; }
if [ ! -d "$W/src/gcc-4.7.4" ]; then
  mkdir -p "$W/src"
  bzcat "$DL/gcc-4.7.4.tar.bz2" | tar -xf - -C "$W/src"
  g=$W/src/gcc-4.7.4
  bzcat "$DL/gmp-4.3.2.tar.bz2" | tar -xf - -C "$g" && mv "$g/gmp-4.3.2" "$g/gmp"
  bzcat "$DL/mpfr-2.4.2.tar.bz2" | tar -xf - -C "$g" && mv "$g/mpfr-2.4.2" "$g/mpfr"
  zcat "$DL/mpc-0.8.1.tar.gz" | tar -xf - -C "$g" && mv "$g/mpc-0.8.1" "$g/mpc"
  sed -i 's/struct ucontext \*uc_/ucontext_t *uc_/; s/^\tstruct ucontext uc;/\tucontext_t uc;/' "$g/libgcc/config/i386/linux-unwind.h"
  sed -i 's/^#if (GCC_VERSION >= 4005) && (defined(__i386__) || defined(__x86_64__))/#if 0 \&\& (GCC_VERSION >= 4005) \&\& (defined(__i386__) || defined(__x86_64__))/' "$g/libcpp/lex.c"
  # libstdc++: crtl is not glibc (no __GLIBC_PREREQ) and has no gets: the
  # glibc >= 2.15 arm of os_defines.h, which drops the gets declaration
  sed -i 's/^#if __GLIBC_PREREQ(2,15) \&\& defined(_GNU_SOURCE)$/#if 1/' "$g/libstdc++-v3/config/os/gnu-linux/os_defines.h"
  # and libstdc++'s generic os model (ctype through <ctype.h>), not
  # gnu-linux's, which reads glibc's ctype tables (_ISalpha, __ctype_toupper)
  sed -i 's|^      os_include_dir="os/gnu-linux"$|      os_include_dir="os/generic"|' "$g/libstdc++-v3/configure.host"
fi
# what the build generated, placed at this WORK: every directory a compile
# runs in, configure's symlinks, the generated files
while read -r d; do mkdir -p "$W/$d"; done < "$R/dirs"
tab=$(printf '\t')
while IFS=$tab read -r l t; do
  [ -n "$l" ] || continue
  mkdir -p "$(dirname "$W/$l")"
  ln -sfn "$(printf '%s' "$t" | sed "s|@W@|$W|g")" "$W/$l"
done < "$R/symlinks"
tar -xf "$R/gen.tar" -C "$W"
grep -rl '@W@' "$W/build" "$W/predefh.h" "$W/install-extra" 2>/dev/null | while read -r f; do
  sed -i "s|@W@|$W|g" "$f"
done

# the tools the new gcc calls, and crtl's headers as its system headers
B=$W/pxxbin
mkdir -p "$B"
"$PXX" "$R/ar.c" "$B/ar" > "$B/ar.log" 2>&1 || { cat "$B/ar.log"; exit 1; }
ln -sf ar "$B/ranlib"
cp "$R/as.sh" "$B/as" && cp "$R/ld.sh" "$B/ld" && chmod +x "$B/as" "$B/ld"
"$PXX" --emit-obj --shared-runtime "$R/pxxrt-anchor.c" "$B/pxxrt-anchor.o" > "$B/anchor.log" 2>&1 || { cat "$B/anchor.log"; exit 1; }
"$PXX" --emit-obj --shared-runtime --threadsafe "$R/pxxrt-anchor.c" "$B/pxxrt-anchor-ts.o" > "$B/anchor.log" 2>&1 || { cat "$B/anchor.log"; exit 1; }
rm -rf "$W/crtl-include" && cp -r "$PXX_HOME/lib/crtl/include" "$W/crtl-include"
sh "$R/crtl-cxx-fix.sh" "$W/crtl-include"
PATH=$B:$PATH
export PATH

# replay FILE PROGRAM KIND: run each `KIND TAB dir TAB argv` line of FILE as
# PROGRAM argv in WORK/dir, JOBS at a time; a failure leaves N.fail
L=$W/onsite-log
mkdir -p "$L"
replay() {
  f=$1 prog=$2 kind=$3 i=0 n=0
  tab=$(printf '\t')
  while IFS=$tab read -r k dir args; do
    [ "$k" = "$kind" ] || continue
    n=$((n + 1))
    args=$(printf '%s' "$args" | sed "s|@W@|$W|g")
    (
      cd "$W/$dir"
      eval "set -- $args"
      # the exit status too: above 128 the job was killed (137, SIGKILL, is
      # nearly always the OOM killer: JOBS compiles did not fit) and its log
      # has no error to show
      "$prog" "$@" > "$L/$kind.$n.log" 2>&1 || {
        rc=$?
        sig=
        [ "$rc" -gt 128 ] && sig=", killed by signal $((rc - 128))"
        [ "$rc" = 137 ] && sig="$sig (most likely out of memory; try a smaller JOBS)"
        echo "$dir: $args (exit $rc$sig)" > "$L/$kind.$n.fail"
      }
    ) &
    i=$((i + 1))
    if [ "$i" -ge "$JOBS" ]; then wait; i=0; fi
  done < "$f"
  wait
  nf=0
  for x in "$L/$kind".*.fail; do
    [ -e "$x" ] || continue
    nf=$((nf + 1))
    [ "$nf" -le 5 ] && { say "FAILED $(cut -c1-300 "$x")"; tail -3 "${x%.fail}.log"; }
  done
  [ "$nf" = 0 ] || { say "$kind: $nf of $n failed"; exit 1; }
  say "$kind: $n done"
}
# archives FILE: `ar TAB archive TAB members` lines, in order
archives() {
  tab=$(printf '\t')
  while IFS=$tab read -r k a members; do
    [ "$k" = ar ] || continue
    mkdir -p "$(dirname "$W/$a")"
    rm -f "$W/$a"
    # shellcheck disable=SC2086 -- members are paths without spaces
    (cd "$W" && "$B/ar" qc "$a" $members) || { say "ar $a failed"; exit 1; }
  done < "$1"
}

rm -f "$L"/*.fail
replay "$R/units" "$PXX" cc
archives "$R/archives"
replay "$R/links" "$PXX" link
replay "$R/libgcc" "$W/build/gcc/xgcc" xgcc
archives "$R/libgcc"
say "archives done"

# the install
tab=$(printf '\t')
while IFS=$tab read -r dest src; do
  mkdir -p "$(dirname "$W/$dest")"
  cp -p "$W/$src" "$W/$dest"
done < "$R/install"
[ -d "$W/install-extra/prefix" ] && cp -rp "$W/install-extra/prefix/." "$W/prefix/"
say "installed in $W/prefix"

"$W/prefix/bin/gcc" -O2 -o "$W/smoke" "$R/smoke.c" -lm
got=$("$W/smoke")
want=$(cat "$R/smoke.expected")
echo "smoke: $got"
[ "$got" = "$want" ] || { echo "gcc47 onsite: FAIL (want: $want)"; exit 1; }
# with C++ in the recipe (GCC47_LANGS=c,c++ on the build host), g++ too
if [ -x "$W/prefix/bin/g++" ]; then
  "$W/prefix/bin/g++" -O2 -o "$W/smoke-cxx" "$R/smoke.cc"
  got=$("$W/smoke-cxx")
  want=$(cat "$R/smoke-cxx.expected")
  echo "smoke c++: $got"
  [ "$got" = "$want" ] || { echo "gcc47 onsite: FAIL c++ (want: $want)"; exit 1; }
  if [ -f "$R/smoke-eh.cc" ]; then
    "$W/prefix/bin/g++" -O2 -o "$W/smoke-eh" "$R/smoke-eh.cc"
    got=$("$W/smoke-eh")
    want=$(cat "$R/smoke-eh.expected")
    echo "smoke c++ exceptions: $got"
    [ "$got" = "$want" ] || { echo "gcc47 onsite: FAIL c++ exceptions (want: $want)"; exit 1; }
  fi
fi
echo "gcc47 onsite: PASS"
