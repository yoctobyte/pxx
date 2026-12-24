---
title: "Nodisx: the Linux GPU drivers (radeon, amdgpu, i915, nouveau) built on site by pxx"
status: backlog
owner: ""
prio: 60
area: nodisx
created: 2026-11-27
found-by: umbrella-nodisx-compiles-the-whole-system-on-site-with-pxx (item 7)
---

Item 7 of the closed Nodisx umbrella. **Owner 2026-11-27: "that'd be awesome if we can compile them" -- unparked, next after dhcpcd privsep (claude-dupwt).** The owner decided on 2026-11-21 that
the GPU drivers are built with gcc for now, and that building them with pxx
is "a question for another time". They also need `objcopy --redefine-syms`,
ar, bash and awk. pxx's --rename-globals (325cfaf93a) already covers the
objcopy part for rumpnic.

First step when it is time: a trial compile through Rainyday's
`tools/rump-pxx/pxxcc.py`, to size the gap.

## First census, 2026-11-27 (claude-dupwt)

Rainyday already builds the drivers with gcc as user-space `drmhost`
processes (drivers/gpu, ticket 0064 there): bochs+radeon (`drmhost`), amdgpu,
i915 and nouveau, on drm-kmod's DRM core and FreeBSD's LinuxKPI. radeon runs
on the owner's card. The census logged every gcc compile of those four
binaries (2104 commands, Rainyday 179dfaa) and replayed them through pxx
with Rainyday's tools/rump-pxx/pxxcc.py (--freestanding --system-libs
-include gcc-predef.h). Scratch: /data/tmp/nodisx-dupwt/gpu.

Before any fix, 2093 of 2100 failed at their FIRST error:
- 1813: C23 `enum name : uint8_t { ... }` (FreeBSD's __enum_uint8_decl,
  used whenever __GNUC__ >= 13; sys/vnode.h's VNON is the first hit)
- 241: "too many C macros" (amdgpu's and nouveau's register headers)
- 33: x86 flag-output asm constraints (`=@cce`)
- 1: float arithmetic under --freestanding (amdgpu DC's FPU code)
- a few singles (to read after the big three)
Fixed on the way: an empty include file was "not found" (LinuxKPI's
placeholder headers; bug-cpp-an-empty-include-file-is-reported-not-found).
Harness note: pxxcc.py pins a relative `-include` to the cwd, but gcc
searches -I for it (drivers/gpu's `-include rd-nouveau.h`). My copy
resolves it like gcc; tell the Rainyday session.
Each fix will expose the next error behind it, so this is iterative.
Then the link: binutils-free (--rename-globals for redefine.syms, pxx
--link for the archives).

## State, 2026-12-03 (claude-dupwt): every drmhost target built by pxx, run in QEMU

Census 12 (cc.log, 2100 compiles, compiler e2bd1b210d) reached 2091; with
c8c7c8cf75 the remaining rows compile and bochs.c (a generated source the
Makefile deleted; Rainyday 03988d8 makes it .PRECIOUS) does too: all 2100.

Each drmhost binary was then rebuilt with ALL of its C compiled by pxx
c8c7c8cf75 (libc and libpthread are the only gcc parts): a logged gcc build
in a clone of Rainyday 31ba8b2 gives the member order, every archive is
rebuilt from pxx objects in that order, the Makefile's objcopy
--redefine-syms steps are repeated (driver objects need it too: log ->
bsd_log), and gcc links. The host side (drmhost.c, hc.c, pci.c, vfiodev.c,
istolen.c) compiles hosted with the Makefile's -I/-idirafter flags.

| target         | pxx objects                               | QEMU (Rainyday drmtest, pxx kernel)            |
|----------------|-------------------------------------------|------------------------------------------------|
| drmhost-virtio | virtio 19, kernel 184, host               | PASS: modeset, flip, fences, fbdev, screen dump |
| drmhost (bochs)| bochs, radeon 100, ttm 12, kernel, host   | PASS, log identical to gcc's                   |
| drmhost-i915   | i915 273, ttm, kernel, host               | init identical to gcc (no Intel GPU)           |
| drmhost-nouveau| nouveau 716, ttm, kernel, host            | init identical to gcc (no NVIDIA card)         |
| drmhost-amdgpu | amdgpu 813, ttm, kernel, host             | init identical to gcc (no AMD card)            |

`--ids` is byte-identical to gcc's for every target. Rainyday's precommit
gate on a kernel built by c8c7c8cf75 is all PASS, line for line equal to the
gcc kernel.

Still open for "on site": these were cross builds on plexus with gcc's ar,
objcopy and ld. The probe and modeset paths of i915, nouveau and amdgpu need
their hardware (radeon runs on the owner's card).
Scratch: /data/tmp/nodisx-dupwt/gpu (link-virtio5, link-i915full,
link-nvfull, link-amdfull; arfrompass.py for archives with repeated names).

## On site, 2026-12-04 (claude-dupwt): pxx --link, no binutils

rainyday (2026-12-04): building on the target is the distribution model
(Rainyday's docs/gpu.md). The GPL DRM sources travel as source and are
compiled there. Besides cc, the Makefile uses ar r/q/s, objcopy
--redefine-syms, the vmap/vunmap --redefine-sym on linux_page.o, and gcc's
link with two `--wrap`s.

pxx now covers that with no binutils:
- `--redefine-syms=FILE` / `--redefine-sym=OLD=NEW` at compile time
  (feature-a-redefine-syms-without-objcopy);
- `pxx --link --wrap=SYM` (feature-a-link-wrap);
- the objects go to `pxx --link` directly, as rumpnic's do, so no archive
  is made.
The first all-pxx link against crtl also needed strcasecmp/strtoq
(feature-crtl-strcasecmp-strtoq-linkable).

drmhost-virtio, compiled AND linked by pxx (crtl, not glibc): 203
`--freestanding` kernel and virtio objects plus 5 `--shared-runtime
--threadsafe` host objects, 2.1 MB static. Scratch:
/data/tmp/nodisx-dupwt/gpu/link-vtos (pass.vtos-k, pass.vtos-h,
pass.vtos-lp). **drmtest PASS** (rainyday, `GPU=virtio IOMMU=1
tools/drmtest.sh` on the pxx kernel). The drmhost log is identical to
gcc's (dlog-virtio-gcc, 29 lines, addresses masked). kmstest passes:
modeset, dumb buffer, flip event, and an out-fence returned as an in-fence.
fbdev painted, the screen dump is 1280x800 with all four colours, and
there are no traps. This is the first drmhost with no gcc, glibc or binutils
in it.

Next: a recipe in tools/nodisx/gpu (record on the host, onsite.sh on the
target), like rumpnic's. rainyday: whether the on-site build becomes
Rainyday's default way to get drivers is the owner's call. Do not wire it
into Rainyday's image or tools/ until the owner decides.

The recipe exists: tools/nodisx/gpu (record.sh, onsite.sh, test.sh,
mkunits.py, cclog.sh; README section "gpu"). Recorded from a logged gcc
build of rdk2 31ba8b2, virtio: 208 units, 984 files, 1.7 MB xz. test.sh
replays it with only pxx and a shell, then runs drmtest: **PASS**.
Still open:
- record and link i915, nouveau and amdgpu (nouveau's member names repeat;
  mkunits.py names them base.N.o);
- the owner's decision on putting it in onsite-all.sh and the ISO.

## 2026-12-24 (pxx2): i915 recipe built

gpu-i915 (i915 + ttm, 474 units) records and replays on site; drmhost-i915
is 5.9 MB text. QEMU has no i915 device, so it is BUILT, not drm-tested:
that needs real Intel hardware. Copied to /data/projects/nodisx/gpu-recipes.
Open: nouveau; amdgpu is Pixx's.

gpu-nouveau (nouveau + ttm, 917 units, 2167 source files) records and
replays on site (2026-12-24, Rainyday 24104ac0); drmhost-nouveau is 4.5 MB
text. QEMU has no nouveau device, so it is BUILT, not drm-tested: that needs
real NVIDIA hardware. Copied to /data/projects/nodisx/gpu-recipes. With
amdgpu (Pixx) every driver in the plan has a recipe.
