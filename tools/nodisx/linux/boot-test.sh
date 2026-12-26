#!/bin/sh
# boot-test.sh VMLINUZ: boot an on-site kernel in qemu (seven, the host's
# qemu-system-x86_64 and mkfs.ext4) from a virtio ext4 disk whose /init is
# a static pxx-built program that prints a line and powers off. PASS when
# that line comes out on the serial console. The kernel has no initramfs
# and no modules (pc.config), so this is the drivers it was built with.
# feature-nodisx-linux-recipe
set -eu
K=${1:?usage: boot-test.sh VMLINUZ}
T=${TMPDIR:-/tmp}/nodisx-boot.$$
mkdir -p "$T/root"
cat > "$T/init.c" <<'EOF'
#include <stdio.h>
#include <unistd.h>
#include <sys/reboot.h>
int main(void) {
  printf("NODISX-BOOT: init runs on the on-site kernel\n");
  fflush(stdout);
  sync();
  reboot(RB_POWER_OFF);
  return 0;
}
EOF
PXX_HOME=$PWD compiler/pascal26 "$T/init.c" "$T/root/init" > /dev/null
mkdir -p "$T/root/dev" "$T/root/proc" "$T/root/sys"
mkfs.ext4 -q -d "$T/root" "$T/disk.img" 16M
timeout 120 qemu-system-x86_64 -m 512 -nographic -no-reboot -kernel "$K" \
    -drive file="$T/disk.img",format=raw,if=virtio \
    -append "console=ttyS0 root=/dev/vda rw init=/init panic=-1" > "$T/console.log" 2>&1 || true
tail -15 "$T/console.log"
if grep -q "NODISX-BOOT: init runs" "$T/console.log"; then echo "boot-test: PASS"; else echo "boot-test: FAIL (console: $T/console.log)"; exit 1; fi
