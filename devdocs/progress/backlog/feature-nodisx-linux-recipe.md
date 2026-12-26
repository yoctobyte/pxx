---
slug: feature-nodisx-linux-recipe
title: "Nodisx: a Linux recipe (record.sh, onsite.sh) for KERNEL=linux with USERLAND=source"
track: nodisx
prio: 55
type: feature
status: open
created: 2026-12-26
found-by: Pixx
owner: pxx2
blocked-by: []
summary: "Build the Nodisx PC kernel (6.18.70, x86_64_defconfig + pc.config, no modules, no initramfs) on the target with the ladder gcc, pxx's binutils part and nothing else: no flex, bison, bc or perl there."
---

Pixx's request: tools/nodisx/linux/record.sh on the host (NODISX_WORK),
recipe/linux/onsite.sh WORK [DESTDIR] on the target (DL, JOBS, HOSTPATH,
CC from the installed ladder), the result in DESTDIR/boot/vmlinuz plus its
config. Report memory peak and time at 1 and at 4 jobs.

What is there:

- tools/nodisx/nm/nm.c and tools/nodisx/objcopy/objcopy.c (own code, built
  by pxx). objcopy is also `strip` (--strip-debug -o) and `objdump` (-r
  only) by its name, which is what the EFI stub's stubcopy needs. Every
  objcopy/nm form the x86 kernel build calls gives GNU's bytes on the
  6.18 tree (-O binary, -R .comment -S, the vDSO strip, both
  strip_relocs variants, -j .modinfo -O binary, --prefix-symbols); a
  tinyconfig built with them has GNU's System.map and bzImage, byte for
  byte (seven job 20261226-015937-9a10).
- tools/nodisx/libelf (own code): the 23 calls objtool makes, ELF64 LE,
  read whole, written by elf_update. objtool links it statically through a
  stub pkg-config.
- tools/nodisx/linux/genrec.sh: the generators kbuild calls are recorded
  on the host (keyed by tool, arguments and sha256 of the input files,
  the build's top directory normalised to @W@) and replayed on site. A
  defconfig+pc.config build calls exactly four: flex and bison for
  kconfig, bc for timeconst.h, perl for oid_registry.c.
- record.sh, onsite.sh, pc.config, test-onsite.sh (seven: onsite.sh in a
  bwrap where the host's gcc, binutils, flex, bison, bc, perl, python,
  openssl and pahole are /dev/null, the ladder gcc at /mnt/gl).
- Makefile rows: nm/objcopy/strip/objdump against binutils, libelf round
  trip (a rewritten object still links and runs).

Found on the way (the on-site build in test-onsite.sh), fixed:

- gcc47 as.sh/ld.sh took an output of /dev/null for a failure: every
  kbuild compiler probe writes there, so all of them failed (no asm goto,
  no asm inline, no CC_CAN_LINK ...).
- ld.sh's --version did not say "GNU ld": gcc's configure then refuses
  visibility (gcc_cv_ld_hidden=no), and the ladder gcc 15 has no
  HAVE_GAS_HIDDEN. Fixed for the next ladder build; onsite.sh passes
  KCFLAGS=-Wno-error=attributes for the current one (defconfig is WERROR).
- -lpthread links: crtl's pthreads are only in the thread-safe runtime;
  ld.sh links pxxrt-anchor-ts.o (built and installed by the gcc47 recipe).
- crtl headers the host tools need under a gcc whose only system headers
  are crtl's: elf.h relocations, asm/posix_types.h, asm/bitsperlong.h,
  asm-generic/bitsperlong.h, asm/byteorder.h, linux/byteorder/*,
  linux/swab.h, linux/errno.h.
- gas: @GOTOFF and _GLOBAL_OFFSET_TABLE_ as GOTPC in i386 objects (it
  was R_386_32: a vDSO's GOT base would have been wrong wherever it was
  mapped), cmpxchg8b/16b, macro arguments that are registers separated by
  blanks, `(%dx)` in in/out, character constants as macro arguments,
  addr32 in 64-bit code (67 after a segment prefix), pinsr*/pextr*, andn,
  bare crc32, SHA-1's SHA-NI.
- gas, wrong code found by assembling all 144 preprocessed .S files under
  arch/x86 and lib with pxx and with GNU as and comparing objdump -dr:
  pushw/popw of memory had no 0x66 (relocate_kernel_64.S built its
  descriptor-table pointer with the 64-bit push); `. = expr` made a symbol
  named `.` instead of moving the location counter; a right shift was
  arithmetic (gas's is logical: GENMASK_ULL in tdx/seamcall.S gave the
  wrong mask); `.section .data..x,"a"` was not writable (gas gives a
  special name's attributes to its suffixed forms); a branch to a local
  symbol of another section was PLT32 (gas: PC32); `.skip 0` before an
  alignment did not count as data (the nop pattern differed). After
  these, the remaining differences are names: gas keeps the symbol in a
  relocation into an "M" section (pxx uses the section symbol), shows
  another alias, and picks the store form of vmovdqa where that gives a
  2-byte VEX (blake2s-core.S: one byte longer, same instruction).
- nodisx ld: R_386_GOTPC, R_386_GOTOFF, a .got.plt for
  _GLOBAL_OFFSET_TABLE_ as GNU ld makes it.
- pc.config: the signed wireless regdb (default y) selects the trusted
  keyring, whose certs/extract-cert needs OpenSSL; off, under EXPERT.
- crtl: sysexits.h (drivers/tty/vt/conmakehash.c).
- pc.config: CRC_OPTIMIZATIONS=n. lib/crc/x86's PCLMUL templates
  assemble their AVX-512 forms too (EVEX: vpternlogq, vmovdqu8,
  vextracti64x4, ...) and vbroadcasti128, which pxx does not encode.
  Many arch/x86/crypto .S files need more AVX/AVX-512 (vbroadcastss,
  vpbroadcastd, vpinsrq, vpextrq, vpblendvb with four operands, enclu,
  Intel-syntax movzx in twofish); defconfig builds none of them.

- nodisx ld -r padded code between input sections with zeros (GNU ld:
  its NOPs). objtool decodes vmlinux.o's .text from the start, the zeros
  put it out of step: "secondary_startup_64(): can't find starting
  instruction". With NOPs, .text is GNU ld -r's byte for byte and objtool
  gives GNU's warnings.
- readelf: objcopy is also `readelf -r[W]` by its name (GNU's layout),
  lib/vdso's vdso_check greps it; before, with no readelf, the check
  passed silently.

The ladder gcc 15 that test-onsite.sh used (lx/gd2) was configured when
ld.sh's --version did not say "GNU ld": no HAVE_GAS_HIDDEN. Two effects
on the kernel: every visibility attribute warns ("not supported in this
configuration"; fatal under CONFIG_WERROR, also in the EFI stub, which
builds its own CFLAGS without KCFLAGS), and gcc has no
USE_HIDDEN_LINKONCE, so -mfunction-return=thunk-extern emits
`jmp .LRT0`, an internal label it never defines, instead of
`jmp __x86_return_thunk` (every function return of a retpoline kernel).
That kernel cannot link. onsite.sh probes the visibility attribute and
builds without -Werror if the gcc lacks it, but the real fix is a ladder
gcc 15 built with the ld.sh of d13f4711b9 (it says "GNU ld" now).
First on-site run (defconfig + pc.config, seven, JOBS=8, the old ladder
gcc): 24:28 wall, peak RSS 1.36 GB, every object built, objtool stopped at
vmlinux.o (the ld -r padding above).

With a gcc 15.2 rung rebuilt from the existing g14 and the fixed ld.sh
(seven, 56 min at -j12, configure: HAVE_GAS_HIDDEN 1; installed as lx/gd4)
the build has no visibility warnings, no .LRT0 and no warnings at all, and
keeps -Werror. Then, fixed:

- as.sh --version said "pxx gasfront ...": Linux's Kconfig
  (scripts/as-version.sh) refuses any assembler that is not "GNU
  assembler" or LLVM. It says "GNU assembler (pxx gasfront: ...) 2.42".
- crtl's qsort was an insertion sort: modpost on vmlinux.o ran over 13
  minutes. A stable merge sort now (glibc's order).
- objcopy --dump-section NAME=FILE (modules.builtin.modinfo), and an
  output on /dev/ written in place.
- gas: `.set NAME, SYM` written above SYM's label was a deferred equate
  that never reached the symbol table (a global alias vanished); and an
  alias takes SYM's type and size (gas: head_64.S's __pi_ aliases are
  OBJECTs with a size). Across the kernel's 144 x86 .S files the symbol
  tables now differ from gas only by FILE symbols, a .symtab gas leaves
  out when it would be empty, and the .L symbols gas keeps for
  relocations into "M" sections.

- ld -u SYM / --undefined (the decompressor's `-u efi_pe_entry` pulls
  the EFI stub from libstub's lib.a).

Result (seven, job 20261226-132046-d2b8): the bzImage builds on site with
gd4, pxx's binutils part and the replayed generators, flex/bison/bc/perl
hidden: 28:31 wall and 1.41 GB peak RSS at 8 jobs, no warnings;
DESTDIR/boot/{vmlinuz,config,System.map}, vmlinuz 14.7 MB. It boots in
qemu (tools/nodisx/linux/boot-test.sh: virtio ext4 root, a static pxx init
that prints and powers off): PASS. 4 jobs (an earlier run that got to the
decompressor link): 57:54, 1.40 GB, 318% CPU. 1 job (job
20261226-140128-f3b4, from scratch, same config): 2:54:11 wall, 1.41 GB
peak RSS; vmlinuz 14.7 MB again. The peak RSS is GNU time's: the largest
single process (which one was not recorded), not the sum, so at N jobs the machine
also needs room for N compiles beside it. ONSITE_RESUME=1 makes on in the
tree of an earlier run.

Left:

- objcopy does not reorder ET_REL sections as GNU does (rela next to its
  target); harmless for linking, the tinyconfig bzImage was identical.
- A config change means a new record (genrec misses say so by key).
