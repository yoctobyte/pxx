---
slug: umbrella-nodisx-compiles-the-whole-system-on-site-with-pxx
title: "Nodisx: everything an installed Rainyday + the from-source userland system needs is compiled on the target by pxx"
track: C
prio: 70
type: umbrella
status: done
created: 2026-11-26
found-by: owner (yoctobyte), asked of claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "DONE 2026-11-27. On Rainyday, pxx built all 16 Nodisx recipes (toybox, mksh, GNU make, xz, bzip2, zstd, dosfstools, e2fsprogs, util-linux, dhcpcd, dropbear, curl+mbedTLS, sqlite, busybox, Limine, rumpnic) in the guest with only pxx, mksh and toybox, in 18 min on 4 vCPUs. All 43 installed files are byte-identical to the same build on the host (tools/nodisx/test-onsite-rainyday.sh). The Linux GPU drivers stay out of scope: the owner said gcc for now (2026-11-21); follow-up feature-nodisx-linux-gpu-drivers-built-by-pxx."
---

# Nodisx compiles the whole system on site with pxx

Owner, 2026-11-26: *"ideally we can compile all that a Nodisx (rainyday kernel)
userland needs. example, compiling gpl drivers with pxx during install
process."*

Nodisx (`~/nodisx`, its `docs/needs.md` is what each part asks for) is the
installer ISO. It carries no GPL binaries: GPL is source on the ISO, compiled
during the install. pxx is the compiler on the image. A recipe is recorded
once on a build host (`record.sh`, which may use gcc to pre-generate what the
tool's own build would generate) and replayed on the target (`onsite.sh`:
pxx, sh, toybox only). Build time on site does not matter; licences do.

**A part is done when** its recipe is in `tools/nodisx/<tool>/`, the on-site
replay runs with pxx + sh + toybox only, and the tool's own test suite passes
on the pxx build as it does on gcc's. Each one gets its own ticket and a line
in Nodisx's `docs/needs.md`.

## Done (2026-11-26)

| part | licence | evidence |
|---|---|---|
| Rainyday kernel | MIT | builds with TOOLCHAIN=pxx (needs GNU make on site) |
| toybox 0.8.15 | 0BSD | 8a0380e405; 1604/1604 own tests |
| mksh R59c | MirOS | 8a0380e405; check.t equal to gcc's |
| dosfstools 4.2 | GPL-3.0 | 221e72dffc; make check 39 PASS; images byte-identical |
| xz-utils 5.6.3 | 0BSD | make check 18/18; output byte-identical |
| Path B desktop (Xorg, libdrm, pixman, JWM) | MIT-ish | c6be450156, 45e7e28a0f; bundle equal host vs. on site |
| rump kernel, rumpnic | BSD | 471/471 objects; all-pxx rumpnic boots (meta-c-netbsd-rump-kernel-through-pxx) |
| rump USB stack | BSD | 353/353 compile; host smoke attaches xhci0/usb0 |
| e2fsprogs 1.47.1 (mke2fs, e2fsck, tune2fs) | GPL-2.0 | 53f7a94a1d; its own suite 385/385; 10/10 images byte-identical |
| util-linux 2.40.2 (sfdisk, fdisk, blkid) | GPL-2.0/LGPL | tools/nodisx/util-linux; tests 50/50, sub-results equal to gcc's; 6/6 images byte-identical |
| GNU make 4.4.1 | GPL-3.0 | tools/nodisx/make; own suite 1422/1422; Rainyday kernel built with it byte-identical |
| rumpnic on site | BSD + MIT | tools/nodisx/rumpnic; 473 objects by pxx with no binutils (--rename-globals); boots, e1000 + rtl8139 PASS |
| usbhid | MIT | Rainyday's own C; `make -C drivers PXX=pxx` with the on-site GNU make |
| busybox 1.36.1 (the from-source userland's config) | GPL-2.0 | tools/nodisx/busybox; testsuite 763/6, the same as gcc's; Rainyday boots with it |

## Open, in the order to take them

1. ~~GNU make~~ DONE 2026-11-26 (claude-dupwt), see the table.
2. ~~Disk tools~~ DONE 2026-11-26 (claude-dupwt): mke2fs (e2fsprogs 1.47.1),
   sfdisk, fdisk and blkid (util-linux 2.40.2), see the table.
3. ~~rumpnic and usbhid as on-site recipes~~ DONE 2026-11-26 (claude-dupwt),
   see the table.
4. ~~The rest of the bootstrap set~~ DONE 2026-11-26 (pxx2): bzip2, zstd,
   dhcpcd (--disable-privsep, flagged), dropbear, curl + mbedTLS + the
   Mozilla bundle (AES-NI off: software AES, flagged), Limine (the limine
   tool by pxx; the loaders ship as the signed release binaries, reasons in
   its recipe). See tools/nodisx/README.md.
5. ~~the from-source userland~~ DONE: busybox (claude-dupwt, see the table; its
   testsuite found three crtl bugs, all fixed), dropbear (item 4), sqlite
   (pxx2, 4847558ffe; every database file byte-identical to gcc's).
6. ~~The whole on-site build, ON Rainyday~~ **PASS 2026-11-27** (claude-dupwt): the acceptance
   check for 1-5. tools/nodisx/test-onsite-rainyday.sh boots Rainyday with
   the ISO tree (pxx, every recipe, its tarballs; mkiso-tree.sh) and only
   pxx-built toybox and mksh, runs onsite-all.sh in the guest, and compares
   the installed tree file by file with the host's run. First full run
   2026-11-26: 10 of 14 built in the guest; the 4 failures were crtl
   headers the host had silently supplied (pxx2: --no-host-include and the
   headers) and one absolute #include in rumpnic's sources (fixed
   0b92506fc9). The runs after that found five more problems, all fixed:
   two more headers e2fsprogs needed (<linux/unistd.h>, <linux/falloc.h>),
   rumpnic's __FILE__ strings,
   --no-host-include still reading the host's ld.so.cache (81ca69b3d3),
   and wasm32 builds broken by closefrom (63e64b8c0a).
   **Final run, tree 398a2b6cf1 + util-linux:** `onsite-all: 16 built, 0
   failed` in the guest (1079 s, -smp 4, -m 8G). `43 files installed, 0
   differ between guest and host`. Every recipe's own test.sh also passes
   with PXX_NO_HOST_INCLUDE=1.
7. **Linux GPU drivers**, DEFERRED by the owner and moved to
   feature-nodisx-linux-gpu-drivers-built-by-pxx (radeon, amdgpu, i915, nouveau; GPL). Owner
   2026-11-21: built with gcc for now, pxx "a question for another time".
   They also need `objcopy --redefine-syms`, ar, bash and awk. First step
   when it is time: a trial compile through Rainyday's
   `tools/rump-pxx/pxxcc.py`, to size the gap.

## Known costs, not blockers

- A recipe is tied to the pxx that recorded it: the ISO ships that pxx.
- `--link` caches the shared runtime in `$XDG_CACHE_HOME`: the installer
  must point it at a writable directory.
- Runtime speed of what pxx builds: xz compresses ~8x slower than gcc -O2
  (no register allocator). On-site build time is free; the installed tools'
  speed is not.
