#!/bin/sh
# test.sh: PASS/FAIL for the GPU recipe (TARGET=virtio or radeon), on the build host.
#
# Replays the recorded recipe with onsite.sh as the target would: pxx only,
# with no gcc, binutils, make, bash, awk or python on PATH. Then runs the
# on-site drmhost in a Rainyday guest under QEMU with Rainyday's own
# tools/drmtest.sh (GPU=virtio, IOMMU=1): modeset, a flip with an event,
# fences, fbdev, and QEMU's screen dump showing the four bars. PASS is
# drmtest's PASS. virtio is the target QEMU can drive. i915, nouveau and
# amdgpu need their hardware, so their recipes are checked only up to the
# link.
#
#   NODISX_WORK=/data/tmp/nodisx TARGET=virtio tools/nodisx/gpu/test.sh
# Needs record.sh to have run. RAINYDAY (default ~/rainyday) must have a
# built kernel (KERNEL, default its kernel/build/pxx/rainyday.elf), and BB
# is a busybox for the guest (default ~/rainyday-payload/busybox-pxx2829).
# Also QEMU.
set -eu
T=$(cd "$(dirname "$0")" && pwd)
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
TARGET=${TARGET:-virtio}
PXX=${PXX:-$(cd "$T/../../.." && pwd)/compiler/pascal26}
RD=$(cd "${RAINYDAY:-$HOME/rainyday}" && pwd)
KERNEL=${KERNEL:-$RD/kernel/build/pxx/rainyday.elf}
BB=${BB:-$HOME/rainyday-payload/busybox-pxx2829}
R=$W/recipe/gpu-$TARGET
[ -f "$R/units" ] || { echo "test: no recipe; run record.sh first" >&2; exit 1; }
O=$W/gpu-$TARGET-onsite
rm -rf "$O"
# the target has no gcc, python, binutils, make, bash or awk: hide them
mkdir -p "$O/bin"
for t in sh sed tar xzcat sha256sum cat cp mkdir chmod wc grep basename tail rm; do
  ln -s "$(command -v $t)" "$O/bin/$t"
done
env -i PATH="$O/bin" HOME="$O" DL=$W/dl PXX=$PXX JOBS=${JOBS:-3} RECIPE=$R \
  sh "$R/onsite.sh" "$O/work" "$O/root"
size "$O/work/drmhost-$TARGET" | sed "s|$O/work/||"
# radeon's recipe is Rainyday's PLAIN drmhost (build/drmhost: radeon and
# Linux's bochs on ttm), so QEMU's bochs-display drives it: drmtest's default.
case $TARGET in
  virtio) GPUENV="GPU=virtio IOMMU=1" ;;
  radeon) GPUENV="" ;;
  *) echo "gpu-$TARGET recipe: BUILT (no QEMU device for $TARGET; drmtest not run)"; exit 0 ;;
esac
env $GPUENV timeout 300 "$RD/tools/drmtest.sh" "$KERNEL" "$BB" "$O/work/drmhost-$TARGET" > "$O/drmtest.log" 2>&1 || true
if grep -q '^drmtest: PASS' "$O/drmtest.log"; then
  echo "gpu-$TARGET recipe: PASS"
else
  tail -20 "$O/drmtest.log"; echo "gpu-$TARGET recipe: FAIL"; exit 1
fi
