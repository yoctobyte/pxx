#!/bin/sh
# test.sh WORKDIR PXXBIN: the pxx build against the gcc build (record.sh's
# $NODISX_WORK/ntfs-3g-ref): one NTFS image with a file tree (written with
# the gcc build's ntfscp), shrunk by each ntfsresize to the same size; the
# two results must be byte for byte the same, and both pass --check and
# ntfsresize --check (gcc's; ntfsfix -n flags any shrunk image file). PXXBIN: onsite.sh's WORKDIR/bin.
set -eu
W=$1 P=$2 REF=${NODISX_WORK:?}/ntfs-3g-ref/ntfsprogs
mkdir -p "$W"; img=$W/in.img
rm -f "$img"; truncate -s 512M "$img"
"$REF/mkntfs" -q -F -f -L cmp "$img"
i=0
while [ $i -lt 40 ]; do
  head -c $(( (i * 7919) % 3000000 + 1 )) /dev/urandom > "$W/f$i"
  "$REF/ntfscp" -f "$img" "$W/f$i" "file$i.bin" > /dev/null 2>&1 || { echo "test: ntfscp $i failed"; exit 1; }
  i=$((i + 1))
done
"$REF/ntfsresize" --info --force "$img" | grep 'You might resize'
for b in gcc pxx; do
  cp "$img" "$W/$b.img"
  [ $b = gcc ] && R=$REF/ntfsresize || R=$P/ntfsresize
  echo y | "$R" --force --size 300M "$W/$b.img" > "$W/$b.log" 2>&1 || { tail "$W/$b.log"; echo "test: $b shrink failed"; exit 1; }
  "$REF/ntfsresize" --check --force "$W/$b.img" > /dev/null 2>&1 || { echo "test: $b result fails --check"; exit 1; }
  "$REF/ntfsresize" --check --force "$W/$b.img" > /dev/null 2>&1 || { echo "test: $b result fails ntfsresize --check"; exit 1; }
done
if cmp -s "$W/gcc.img" "$W/pxx.img"; then echo "test: ntfsresize: pxx and gcc builds give the same image, byte for byte"
else echo "test: ntfsresize: the images DIFFER: $(cmp -l "$W/gcc.img" "$W/pxx.img" | wc -l) bytes"; exit 1; fi
