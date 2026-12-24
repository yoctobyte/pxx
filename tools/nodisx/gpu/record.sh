#!/bin/sh
# record.sh: write the GPU recipe that onsite.sh replays on the target.
#
# HOST SIDE. Needs a logged gcc build of one drmhost target (CCLOG) in a
# Rainyday tree (RAINYDAY: a CLEAN CLONE, not your checkout; its
# drivers/gpu/build holds the patched sources and generated headers the
# compiles read):
#   make -C $RAINYDAY/drivers/gpu CC=$PWD/tools/nodisx/gpu/cclog.sh \
#        CCLOG=/abs/cc.log build/drmhost-virtio
# (TARGET=radeon is the PLAIN drmhost: make target build/drmhost, radeon and
# bochs on ttm. Its binary is still called drmhost-radeon here.)
# plus the trees that build read: KMOD (drm-kmod), FBSD (freebsd-src),
# LINUX (linux-6.14), GPU_ARCH_DIR (kflags.sh's $TMPDIR/rainyday-gpu-arch, which
# a later build rewrites, so record right after the gcc build; run that build
# with TMPDIR on a disk that is not cleaned, because a periodic /tmp wipe takes
# the arch headers and the logged paths then lead nowhere) and GCCINC
# (gcc's own include directory, which the kernel side's -isystem names:
# stddef.h, stdarg.h, stdint.h, under the GCC Runtime Library Exception).
# Also python3, strace and pxx.
# Writes $NODISX_WORK/recipe/gpu-$TARGET/:
#   units        the compile list in link order (mkunits.py)
#   target       the drmhost target's name (virtio, i915, ...)
#   sources.list the source tarball and its sha256
# and $NODISX_WORK/dl/gpu-$TARGET-src.tar.xz: EXACTLY the files the
# compiles open (every unit compiled once here under strace), under r/
# (Rainyday), k/ (drm-kmod), f/ (FreeBSD), l/ (Linux), a/ (the generated
# arch headers) and g/ (gcc's headers).
#
#   NODISX_WORK=/data/tmp/nodisx TARGET=virtio CCLOG=/abs/cc.log \
#     RAINYDAY=/abs/rainyday-clone tools/nodisx/gpu/record.sh
set -eu
T=$(cd "$(dirname "$0")" && pwd)
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
# the physical path: make logs it so, and the recipe strips $W-based prefixes
# from that log (a symlinked NODISX_WORK left absolute paths in the units)
mkdir -p "$W" && W=$(cd "$W" && pwd -P)
TARGET=${TARGET:?set TARGET (virtio, radeon, i915, nouveau, amdgpu)}
CCLOG=${CCLOG:?set CCLOG to the logged gcc build}
RD=$(cd "${RAINYDAY:?set RAINYDAY to a clean Rainyday clone}" && pwd)
KMOD=$(cd "${KMOD:-$HOME/gpu-ref/drm-kmod}" && pwd)
FBSD=$(cd "${FBSD:-$HOME/gpu-ref/freebsd-src}" && pwd)
LINUX=$(cd "${LINUX:-$HOME/gpu-ref/linux-6.14}" && pwd)
# GPU_ARCH_DIR, not ARCH: build systems export ARCH as the CPU (Nodisx and
# kbuild set ARCH=x86_64). ARCH is still read when it names a directory.
if [ -z "${GPU_ARCH_DIR:-}" ] && [ -n "${ARCH:-}" ] && [ -d "$ARCH" ]; then GPU_ARCH_DIR=$ARCH; fi
ARCH=$(cd "${GPU_ARCH_DIR:-${TMPDIR:-/tmp}/rainyday-gpu-arch}" && pwd)
[ -d "$ARCH/gen" ] || { echo "record: $ARCH has no gen/: rebuild the gcc build (the arch headers are gone)" >&2; exit 1; }
GCCINC=$(cd "${GCCINC:-$(gcc -print-file-name=include)}" && pwd)
PXX=${PXX:-$(cd "$T/../../.." && pwd)/compiler/pascal26}
JOBS=${JOBS:-3}
R=$W/recipe/gpu-$TARGET
H=$W/gpu-$TARGET-record
rm -rf "$R" "$H"
mkdir -p "$R" "$H/obj" "$W/dl"

python3 -I "$T/mkunits.py" "$CCLOG" "R=$RD,K=$KMOD,F=$FBSD,L=$LINUX,A=$ARCH,G=$GCCINC" > "$R/units"
echo "$TARGET" > "$R/target"
echo "record: $(wc -l < "$R/units") units"
# the host side (drmhost.o: main) must be in the log. In a Rainyday tree that
# built another target first, make does not recompile build/h/, the log has
# no host compiles, and the recipe then fails only at the on-site link ("no
# object defines main"), hours later: nouveau after i915
grep -q '^drmhost\.o h ' "$R/units" || {
  echo "record: $CCLOG has no compile of host/drmhost.c: build/h/ was already built; remove its objects and rebuild under cclog.sh" >&2
  exit 1
}
# ...and so must every object the gcc link used: the shared kernel.a, ttm.a
# and host.a of an earlier target are not recompiled either (nouveau after
# i915: 31 undefined bsd_* at the on-site link). The link line's archive
# members and loose objects, counted against the units.
need=$(python3 -I - "$CCLOG" <<'PY'
import shlex, subprocess, sys
link = [l for l in open(sys.argv[1]) if 'drmhost-' in l and ' -c ' not in l and "'-c'" not in l]
if not link: print(0); sys.exit()
cd, cmd = link[-1].split(' && ', 1)
d = cd[3:].strip()
n = 0
for a in shlex.split(cmd)[1:]:
    if a.endswith('.a'):
        n += len(subprocess.run(['ar', 't', a], cwd=d, capture_output=True, text=True).stdout.split())
    elif a.endswith('.o'):
        n += 1
print(n)
PY
)
have=$(wc -l < "$R/units")
[ "$have" -ge "$need" ] || {
  echo "record: $CCLOG compiles $have units, but the gcc link used $need objects: some were built before the log (another target's kernel.a/ttm.a/host.a); build into a fresh OUT= under cclog.sh" >&2
  exit 1
}

# compile each once, here, under strace, exactly as onsite.sh will: what
# the compiles open is the source set
subst="s|@R@|$RD|g; s|@K@|$KMOD|g; s|@F@|$FBSD|g; s|@L@|$LINUX|g; s|@A@|$ARCH|g; s|@G@|$GCCINC|g"
K="--freestanding -msse2 --system-libs -include $RD/docs/rump-pxx/harness/gcc-predef.h --redefine-syms=$RD/drivers/gpu/redefine.syms"
one() {
  obj=$1; kind=$2; dir=$3; src=$4; shift 4
  set -- $(echo "$*" | sed "$subst")
  dir=$(echo "$dir" | sed "$subst")
  src=$(echo "$src" | sed "$subst")
  case $kind in
    k) set -- $K "$@" ;;
    p) set -- $K --redefine-sym=vmap=lkpi_vmap_unused --redefine-sym=vunmap=lkpi_vunmap_unused "$@" ;;
    h) set -- --shared-runtime --threadsafe "$@" ;;
  esac
  ( cd "$dir" && strace -f -qq -e trace=open,openat -e status=successful -o "$H/obj/$obj.trace" \
      "$PXX" --emit-obj "$@" "$src" "$H/obj/$obj" ) > "$H/obj/$obj.log" 2>&1 \
    || echo "record: FAILED $obj: $(grep -m1 error "$H/obj/$obj.log")"
}
i=0
while read -r line; do
  # shellcheck disable=SC2086
  one $line &
  i=$((i + 1))
  if [ "$i" -ge "$JOBS" ]; then wait; i=0; fi
done < "$R/units"
wait

# the files under the roots that were opened, as tarball paths
cat "$H"/obj/*.trace | sed -n 's/^[0-9]* *open[at]*([^"]*"\([^"]*\)".*/\1/p' | sort -u > "$H/opened"
python3 -I - "$H/opened" "$RD" "$KMOD" "$FBSD" "$LINUX" "$ARCH" "$GCCINC" > "$H/files" <<'PY'
import os, sys
opened, *roots = sys.argv[1:]
tags = ["r", "k", "f", "l", "a", "g"]
pairs = sorted(zip(roots, tags), key=lambda p: -len(p[0]))
out = set()
for p in open(opened):
    p = p.rstrip("\n")
    if not p.startswith("/") or not os.path.isfile(p):
        continue
    for cand in (os.path.normpath(p), os.path.realpath(p)):
        hit = next(((r, t) for r, t in pairs if cand.startswith(r + "/")), None)
        if hit:
            out.add(hit[1] + "/" + cand[len(hit[0]) + 1:])
            break
print("\n".join(sorted(out)))
PY
# the licences travel with the code they cover: no compile opens them, so
# they are added by name. Each root's top-level COPYING/LICENSE*/COPYRIGHT,
# and the kernel's GPL-2.0 text and syscall note (its COPYING only points
# at LICENSES/). Asked for by rainyday-2.
for rt in "r:$RD" "k:$KMOD" "f:$FBSD" "l:$LINUX" "a:$ARCH" "g:$GCCINC"; do
  t=${rt%%:*} d=${rt#*:}
  for n in COPYING COPYING.LIB LICENSE LICENSE.md LICENSE.txt COPYRIGHT \
           LICENSES/preferred/GPL-2.0 LICENSES/exceptions/Linux-syscall-note; do
    [ -f "$d/$n" ] && echo "$t/$n"
  done
done >> "$H/files"
sort -u -o "$H/files" "$H/files"
mkdir -p "$H/stage"
ln -s "$RD" "$H/stage/r"
ln -s "$KMOD" "$H/stage/k"
ln -s "$FBSD" "$H/stage/f"
ln -s "$LINUX" "$H/stage/l"
ln -s "$ARCH" "$H/stage/a"
ln -s "$GCCINC" "$H/stage/g"
tar -C "$H/stage" -h --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 -cf "$H/src.tar" -T "$H/files"
# a shipped file that #includes an ABSOLUTE path under a root would build
# only where that root sits (rumpnic's record.sh found one): refuse it here
# rather than ship it
if tar -C "$H/stage" -h -cf - -T "$H/files" | tar -xOf - | \
   grep -qE "^[[:space:]]*#[[:space:]]*include[[:space:]]+\"($RD|$KMOD|$FBSD|$LINUX|$ARCH|$GCCINC)/"; then
  echo "record: a shipped file #includes an absolute host path" >&2; exit 1
fi
xz -9 -T1 < "$H/src.tar" > "$W/dl/gpu-$TARGET-src.tar.xz"
sum=$(sha256sum "$W/dl/gpu-$TARGET-src.tar.xz" | cut -d' ' -f1)
echo "gpu-$TARGET-src.tar.xz $sum" > "$R/sources.list"
cp "$T/onsite.sh" "$R/onsite.sh"
{ git -C "$T" rev-parse HEAD 2>/dev/null || echo unknown
  echo "rainyday: $(git -C "$RD" rev-parse --short HEAD 2>/dev/null || echo '?')"
  echo "drm-kmod: $(git -C "$KMOD" rev-parse --short HEAD 2>/dev/null || echo '?')"
  echo "freebsd: $(git -C "$FBSD" rev-parse --short HEAD 2>/dev/null || echo '?')"
  echo "linux: $(basename "$LINUX")"; } > "$R/RECIPE"
echo "record: $(wc -l < "$H/files") source files, $(wc -c < "$W/dl/gpu-$TARGET-src.tar.xz") bytes xz"
