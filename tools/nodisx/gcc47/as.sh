#!/bin/sh
# as.sh: an `as` for on-site builds, pxx's GNU-syntax assembler front end
# (gasfront) behind the name gcc calls: `as [--64|--32] [-o OUT] [IN.s]`.
# --32 (gcc -m32, -m16: Linux's realmode and boot code) makes an i386
# object, ELF32.
# Installed as `as` first on PATH, gcc's configure takes it for the target
# assembler and probes its features by assembling, so what it reports is
# what pxx supports. Plain sh, for a target with pxx, sh and toybox only.
# PXX names pxx (default: pxx on PATH). Input `-` or none is stdin.
# feature-nodisx-gcc-4-7-4-built-by-pxx
pxx=${PXX:-pxx}
out=a.out
in=
target=
while [ $# -gt 0 ]; do
  case $1 in
    -o) out=$2; shift 2 ;;
    -o*) out=${1#-o}; shift ;;
    --version|-v|-V)
      # "GNU assembler" and a version: Linux's Kconfig (as-version.sh)
      # refuses any other assembler; gcc's configure still probes every
      # feature by assembling. feature-nodisx-linux-recipe
      echo "GNU assembler (pxx gasfront: an as for pxx-built toolchains) 2.42"; exit 0 ;;
    --32) target=--target=i386; shift ;;
    --64) target=; shift ;;
    -I|--defsym|-march|-mtune) shift 2 ;;
    -) in=; shift ;;
    -*) shift ;;
    *) in=$1; shift ;;
  esac
done
tmp=
if [ -z "$in" ]; then
  tmp=${TMPDIR:-/tmp}/pxxas.$$.s
  cat > "$tmp" || exit 1
  in=$tmp
fi
case $in in
  *.s|*.S|*.asm) src=$in ;;
  *)
    # pxx picks the front end by extension: give it one
    src=${TMPDIR:-/tmp}/pxxas.$$.in.s
    cp "$in" "$src" || exit 1
    [ -n "$tmp" ] && rm -f "$tmp"
    tmp=$src ;;
esac
log=${TMPDIR:-/tmp}/pxxas.$$.log
"$pxx" $target --emit-obj "$src" "$out" > "$log" 2>&1
rc=$?
if [ $rc -ne 0 ] || [ ! -e "$out" ]; then
  cat "$log" >&2
  [ $rc -ne 0 ] || rc=1
fi
rm -f "$log"
[ -n "$tmp" ] && rm -f "$tmp"
exit $rc
