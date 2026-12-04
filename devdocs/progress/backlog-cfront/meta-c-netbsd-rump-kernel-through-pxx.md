---
slug: meta-c-netbsd-rump-kernel-through-pxx
track: C
prio: 50
type: meta
status: backlog
created: 2026-11-15
found-by: pxx (Nilix seat) trial build at 4225bfacc1
tags: [cfront, nilix, freestanding, inline-asm, link]
blocked-by: []
summary: "STATUS 2026-11-19 (rd): the summary below this line was stale. A librump built entirely by pxx LINKS AND BOOTS since ac091638d7 (2026-11-18, frank-user: 229/229 objects renamed and archived as NetBSD does, gcc's librumpuser, \"rump kernel init complete, rv 0\"); 487/488 compile at 7deee32b0f. Every repro in Rainyday docs/rump-pxx compiles and its silent-gap check matches gcc (re-measured 2026-11-19, below; s09 fixed in 7dade5d0b0). Also: rumpnic passed with e1000 and rtl8139 attached from 471/471 pxx objects (2026-11-18, frank-user, harness ~/rump-pxx-work, frozen). USB from pxx objects (rd, 2026-11-19, devdocs/rump-usb-smoke/): 353/353 compiles of a gcc rump build with libpci_usbhc/libusb/libumass/libscsipi/libdisk, 341/341 archive members from pxx; a host-only smoke run attaches xhci0 and usb0 to a stub xHCI with a console identical to gcc's (both stop at the same usbdi assertion where the stub ends). if_wm is rumpnic's e1000 (wm0), already attached. Open: umass/sd attached to a real device (qemu-xhci + usb-storage through vfio, a VM harness Rainyday's own usbhid does not use: it has in-tree xhci/usb drivers). s01 is done too (7237dd84bf: a baked C const object is its own .rodata.<name>, as gcc; ones holding addresses stay writable like .data.rel.ro). The former CAVEAT (plain --emit-obj ran C initialisers in the init thunk, so link sets read NULL before .init_array) is gone since 6cdc4bea7e: every x86-64 C --emit-obj bakes them (feature-c-plain-emit-obj-bakes-c-initialisers). Original: 126/485 compiled, nothing linked."
---

# NetBSD rump kernel through pxx

The source of truth is ~/nilix/docs/rump-pxx/README.md (gap numbers below are its own).
This is the order pxx takes them in, and why.

1. **Silent wrong objects that any C program can hit:**
   - S10: `extern T *const a, *const b;` defines b.
   - S11: a function declared through a function typedef becomes an object.
   - S6: `mode(__DI__)` gives size 4.
   - S7: a union cast faults.
   - S5: `weak` is ignored.

   They pass compilation and break at link or run time, so they come before
   anything that only refuses.
2. **The two items that block almost every file:** gcc's predefined type
   macros (1) and `_Pragma` (2).
3. **Declarators** (8, 9, 12, 18), plus `__typeof__` / `__typeof_unqual__` /
   `__builtin_offsetof` (7, 10, 14).
4. **Pointer casts in static initialisers under `--freestanding`** (6).
5. **Inline asm** (3-5): skip unused static inline bodies first, then constraint
   alternatives and memory outputs. feature-c-inline-asm-plus-m-read-write-memory-operand
   is part of 5.
6. **Freestanding builtins and header synthesis under `-nostdinc`** (11, 13, 15-17).
7. **The rest of the silent object gaps:**
   - S1: section attribute, `__start_`/`__stop_`.
   - S2: constructors in `--emit-obj`.
   - S3/S4: file-scope asm, asm labels.
   - S8: `__thread` in objects.
   - S9: visibility.

   S1 and S2 need the linker side too.
8. **Tools:**
   - a `.S` assembler;
   - `--link` taking archives and foreign objects;
   - nm/objcopy equivalents (host binutils already work on pxx objects).

Each fixed gap gets its own done ticket with the repro as a test.

Nilix was named Gibux until 2026-11-17 (githome:gibux is frozen; the ticket slug keeps the old name).

## Re-measured 2026-11-19 (rd)

Rainyday docs/rump-pxx/repros/run.sh against pxx at 8d21004d32 plus the
visibility fix: all 53 repros (g01..g40, s01..s12) compile. Checked the
s* repros' CHECK lines against gcc's objects:
- s02 (constructors), s03 (file-scope asm: feature-c-file-scope-asm-that-defines-code),
  s04, s05, s10, s11, s12: symbols match gcc's.
- s06 `8 1` and s07 `5`: gcc's output.
- s08: .tdata with R_X86_64_GOTTPOFF (initial-exec; gcc writes local-exec
  TPOFF32 for an executable-bound object; both link).
- s09: fixed here (bug-c-visibility-attribute-was-ignored).
- s01: the section and __start_/__stop_ work; the pointed-to
  `static const struct ls lsv` is .bss filled at start-up in a hosted object
  and .data with --freestanding, where gcc uses .rodata. Writable rather than
  read-only, same values.
What is left is the real link of the rump libraries, which needs the
Rainyday side to try it again.


## 2026-11-21: the all-pxx rumpnic boots

Two pxx fixes were needed for the real link and the boot:
- feature-a-pxx-link-has-no-elf-tls (ELF TLS in `pxx --link`);
- bug-c-thread-local-is-shared-in-emit-obj-without-system-libs (a `__thread`
  in a plain object was shared, and so were crtl's pthread keys).

Confirmed by Rainyday at 37dc0dfe2d: with ALLPXX=1 (458 rump objects plus
librumpuser, virtif_user, rumpnic, vfiodev and confine, linked by pxx, with
no glibc or gcc strings in the binary), tools/rumpnictest.sh passes for
e1000, rtl8139 (behind the IOMMU, as uid 150 under seccomp) and pcnet. That
covers DHCP, ping, and an HTTP fetch with the right md5. It is in Rainyday's
regression suite. Nothing is open on the pxx side for this; the ticket stays
as the umbrella until Rainyday reports the next gap.

## Re-measured 2026-11-27 (pxx session), pxx 10464a0e64

Rainyday's docs/rump-pxx/repros/run.sh, run from a copy outside both trees:
all 54 repros compile. For each symbol gcc's object defines, the s* objects
give the same nm type, except s08, where a zero-initialised `__thread` is
`D` (.tdata, PROGBITS) where gcc has `B` (.tbss, NOBITS). That is by design
(elfreader.inc: "pxx writes no .tbss"). It costs the zero bytes in the TLS
template, and pxx --link refuses a foreign object's NOBITS TLS input. No
regression since 11-19. Nothing is open on the pxx side.

## Re-measured 2026-12-04 (pxx2), pxx 3bb2ff572a

A full rebuild in a scratch clone of Rainyday (be6ce51): tools/rump-build.sh
(476 compiles, gcc), then tools/rump-pxx-build.sh with ALLPXX=1.

- Before the fix (pxx at fe035fa88f, the same as latest-4d085d6d80 on this
  point): 39 of the 476 files were refused with "redefinition of 'struct
  __ctassert__INCLUDE_LEVEL___N_struct'". pxx did not define gcc's
  __COUNTER__ or __INCLUDE_LEVEL__, so NetBSD's __CTASSERT named two asserts
  on one line number of two headers alike. That was silent until eed11b7189
  (a struct redefined with a different body is refused). Fixed in 3bb2ff572a.
- After: all 476 compile. All 19 archives rumpnic links are pxx objects
  only. rumpnic links (gcc's librumpuser), and so does rumpnic.pxx (463 rump
  objects and 15 hosted ones, linked by pxx, nothing of gcc's).
- tools/rumpnictest.sh with Rainyday's gcc kernel passes all six:
  e1000, rtl8139 (IOMMU=1, as uid 150) and virtio, each for rumpnic and
  for rumpnic.pxx (DHCP, ping, HTTP fetch with the right md5).

Note for a frozen compiler: PXX must point into a tree with compiler/builtin
and lib/ beside it (as tools/pxx_publish_latest.sh lays it out). A bare copy
of pascal26 fails 458 files with "unit source not found: builtinheap".
Nothing is open on the pxx side.
