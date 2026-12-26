#!/bin/sh
# ld.sh: an `ld` for on-site builds, `pxx --link` behind the name gcc's
# driver calls. gcc 4.7.4 hands its ld a glibc-shaped line (crt1.o crti.o
# crtbegin.o ... -lgcc -lc ... crtend.o crtn.o, -dynamic-linker, -m ...).
# The program's libc here is crtl, so:
#   - glibc's start files are dropped: pxx --link supplies _start (argv,
#     environ, .init_array), and crtl is the C library;
#   - -lc -lm -lpthread -ldl -lrt -lgcc_s are dropped (crtl has them);
#     other -lNAME resolve to libNAME.a on the -L path, as ld does;
#   - pxxrt-anchor.o (next to this script, or $PXXLD_ANCHOR) is added: it
#     makes pxx --link add crtl's runtime object. With -lpthread it is
#     pxxrt-anchor-ts.o ($PXXLD_ANCHOR_TS) instead, the anchor compiled
#     --threadsafe: crtl's pthreads are only in the thread-safe runtime
#     (Linux's scripts/sorttable links -lpthread). feature-nodisx-linux-recipe
# Static only. Plain sh, for a target with pxx, sh and toybox only.
# NOT YET: crtbegin/crtend's .ctors walk (C++ static constructors), and
# shared libraries. feature-nodisx-gcc-4-7-4-built-by-pxx
pxx=${PXX:-pxx}
here=$(dirname "$0")
anchor=${PXXLD_ANCHOR:-$here/pxxrt-anchor.o}
anchor_ts=${PXXLD_ANCHOR_TS:-$here/pxxrt-anchor-ts.o}
out=a.out
libdirs=
objs=
# objs is a list of single-quoted words, for the eval below: paths may hold
# spaces
add() { objs="$objs '$(printf '%s' "$1" | sed "s/'/'\\\\''/g")'"; }
lib() {
  case $1 in pthread) anchor=$anchor_ts; return 0 ;; esac
  case $1 in c|m|dl|rt|gcc_s|util|crypt) return 0 ;; esac
  for d in $libdirs; do
    [ -f "$d/lib$1.a" ] && { add "$d/lib$1.a"; return 0; }
  done
  # gcc's static link asks for -lgcc_eh; built with --disable-shared, its
  # unwinder is in libgcc.a and there is no libgcc_eh.a
  [ "$1" = gcc_eh ] && return 0
  echo "ld: cannot find -l$1 (static libraries only: lib$1.a on the -L path)" >&2
  exit 1
}
while [ $# -gt 0 ]; do
  case $1 in
    -o) out=$2; shift 2 ;;
    -o*) out=${1#-o}; shift ;;
    -L) libdirs="$libdirs $2"; shift 2 ;;
    -L*) libdirs="$libdirs ${1#-L}"; shift ;;
    -l) lib "$2"; shift 2 ;;
    -l*) lib "${1#-l}"; shift ;;
    -m|-dynamic-linker|-plugin|-z|-soname|-rpath|-rpath-link|-e|--entry|-T|-Map|-y)
      shift 2 ;;
    --version|-v|-V)
      # "GNU ld" and a version: gcc's configure takes .hidden (visibility)
      # support only from a GNU ld it can date. feature-nodisx-linux-recipe
      echo "GNU ld (pxx --link: an ld for pxx-built toolchains; static, crtl as libc) 2.42"; exit 0 ;;
    -*) shift ;;   # --eh-frame-hdr, --as-needed, --hash-style=, -static, --build-id ...
    */crt1.o|*/Scrt1.o|*/gcrt1.o|*/crti.o|*/crtn.o|crt1.o|crti.o|crtn.o) shift ;;
    */crtbegin*.o|*/crtend*.o|crtbegin*.o|crtend*.o) shift ;;
    *) add "$1"; shift ;;
  esac
done
[ -f "$anchor" ] || { echo "ld: $anchor is missing (pxx --emit-obj --shared-runtime pxxrt-anchor.c)" >&2; exit 1; }
add "$anchor"
log=${TMPDIR:-/tmp}/pxxld.$$.log
eval "set -- $objs"
"$pxx" --link -o "$out" "$@" > "$log" 2>&1
rc=$?
if [ $rc -ne 0 ] || [ ! -e "$out" ]; then
  cat "$log" >&2
  [ $rc -ne 0 ] || rc=1
fi
rm -f "$log"
exit $rc
