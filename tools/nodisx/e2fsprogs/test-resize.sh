#!/bin/sh
# test-resize.sh WORKDIR PXXBIN: resize2fs, the pxx build against the gcc
# build ($NODISX_WORK/e2fsprogs-ref): one ext4 image with a file tree
# (mke2fs -d), shrunk by each resize2fs; the results must be the same, byte
# for byte (E2FSPROGS_FAKE_TIME fixes the times both write), and pass e2fsck.
set -eu
W=$1 P=$2 REF=${NODISX_WORK:?}/e2fsprogs-ref
export E2FSPROGS_FAKE_TIME=1798500000 MKE2FS_CONFIG=/nonexistent
mkdir -p "$W/tree"; i=0
while [ $i -lt 60 ]; do head -c $(( (i * 7919) % 2000000 + 1 )) /dev/urandom > "$W/tree/f$i"; i=$((i + 1)); done
mkdir -p "$W/tree/d/e"; echo x > "$W/tree/d/e/g"; ln -sf ../f1 "$W/tree/d/link"
img=$W/in.img; rm -f "$img"; truncate -s 512M "$img"
"$REF/misc/mke2fs" -q -F -t ext4 -U 0b3c1b4e-0000-4000-8000-000000000001 -E hash_seed=0b3c1b4e-0000-4000-8000-000000000002 -d "$W/tree" "$img"
"$REF/resize/resize2fs" -P "$img" 2>/dev/null | tail -1
for b in gcc pxx; do
  cp "$img" "$W/$b.img"
  [ $b = gcc ] && R=$REF/resize/resize2fs || R=$P/resize2fs
  "$R" "$W/$b.img" 200M > "$W/$b.log" 2>&1 || { cat "$W/$b.log"; echo "test: $b shrink failed"; exit 1; }
  "$REF/e2fsck/e2fsck" -fn "$W/$b.img" > /dev/null 2>&1 || { echo "test: $b result fails e2fsck -fn"; exit 1; }
done
if cmp -s "$W/gcc.img" "$W/pxx.img"; then echo "test: resize2fs: pxx and gcc builds give the same image, byte for byte"
else echo "test: resize2fs: the images DIFFER: $(cmp -l "$W/gcc.img" "$W/pxx.img" | wc -l) bytes"; exit 1; fi
