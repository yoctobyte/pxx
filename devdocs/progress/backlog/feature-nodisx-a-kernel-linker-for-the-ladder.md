---
id: feature-nodisx-a-kernel-linker-for-the-ladder
title: "A linker for kernels: ld -r and GNU linker scripts, for Linux 6.18 built by the ladder's gcc"
status: backlog
priority: 2
area: nodisx
blocked-by: []
summary: "Linux 6.18 now compiles and assembles with the ladder's gcc 15.2 and pxx's as and ar; its links need what pxx --link is not: ld -r partial links, GNU linker scripts, --emit-relocs, and a shared object for the vDSO."
---

Where it stands (feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15):
x86_64 tinyconfig compiles and assembles (all but three AVX crypto files)
and its archives build; the first links fail because pxx --link refuses
the kernel's sections:

    pxx --link: arch/x86/realmode/rm/header.o: allocated section '.header'
    is not one pxx emits

pxx --link is a linker for programs: static, pxx's runtime anchor, crtl
as libc, the sections pxx and gcc emit. The kernel's links are of another
kind:

- `ld -r` (partial links): vmlinux.o from vmlinux.a (--whole-archive, a
  thin archive), and others along the way. Same-named sections
  concatenated with their alignment, symbols merged (locals kept,
  renumbered; globals resolved), relocations rebased and renumbered,
  SHT_GROUP/COMDAT, .note.GNU-stack.
- GNU linker scripts (-T): realmode.lds, vdso.lds, vmlinux.lds:
  SECTIONS with output sections at addresses, `. = ALIGN(...)`, symbol
  assignments, `*(.text .text.*)` patterns, KEEP, /DISCARD/, PROVIDE,
  ASSERT, AT() (load addresses), PHDRS, ENTRY, OUTPUT_FORMAT/ARCH,
  INCLUDE. Output: a static ELF executable with every relocation applied,
  and --emit-relocs (the relocations kept: realmode and vmlinux use them,
  arch/x86/tools/relocs reads them).
- vdso64.so: -shared, -soname, --hash-style=both, --build-id: a small
  shared object (dynamic section, dynsym, hash, gnu hash, note).
- Around it the build runs binutils tools too: objcopy (-O binary, -j,
  --remove-section), nm, objdump in places, readelf, strip. On seven
  these are the host's; on Nodisx they would need pxx-built ones.

Proposed shape: a separate linker in C, tools/nodisx/ld (as
tools/nodisx/ar is), compiled by pxx, that gcc's ld.sh hands kernel links
to (anything with -r, -T or -shared), leaving program links to pxx --link.
Order: -r first (it is self-contained and checkable against GNU ld -r
byte-for-symbol), then scripts for realmode.lds (small), then vmlinux.lds,
then -shared for the vDSO.

Owner question (not decided here): GNU binutils built by the ladder's gcc,
as a separate Nodisx part, would give a real as and ld at once. It is GPL,
so it cannot be in pxx; whether Nodisx may ship it as a part is a
licensing and distribution decision for the owner and Pixx.

## Progress, 2026-12-26

- `ld -r` (landed 66578a96d7): kernel/, mm/, fs/, init/ built-in.a link
  to the same symbols, relocation count and section bytes as GNU ld -r.
- `ld -T SCRIPT`: the script reader and layout are in ld.c (SECTIONS,
  PHDRS with FILEHDR, AT/ADDR/ALIGN/SUBALIGN, fill, KEEP, SORT,
  EXCLUDE_FILE, PROVIDE[_HIDDEN], ASSERT, BYTE..QUAD, (NOLOAD) (INFO),
  /DISCARD/, VERSION), repeated until it settles, orphans placed by kind,
  every relocation applied, --emit-relocs, --build-id (a 160-bit hash, not
  SHA-1), ELF64 and ELF32 (i386, REL) in and out. test/nodisx_ld/script.lds
  links to GNU ld's section bytes and symbols.
- `-shared` for the vDSO: .hash, .dynsym, .dynstr, .dynamic, .gnu.version,
  .gnu.version_d made by the linker; glibc dlopen()s such an object and
  dlvsym() finds LINUX_2.6 symbols. Linux's vdso64.so.dbg links and vdso2c
  takes it. GNU makes `local: *` symbols local in .symtab as well; this
  ld leaves them global (vdso2c does not mind).
- realmode.elf links (ELF32, --emit-relocs) and arch/x86/tools/relocs
  reads it.
- `-pie` is linked as a static executable: the compressed kernel's script
  asserts no GOT, PLT or dynamic relocations and only its binary image is
  used.
- vmlinux by vmlinux.lds (vmlinux.o, .vmlinux.export.o,
  version-timestamp.o from the seven build): the same program headers,
  entry, every section's bytes but the build-id note, and the same
  objcopy -O binary image as GNU ld (19 bytes: the id). Fixed on the way:
  a PROVIDE is evaluated only when its symbol is wanted (vmlinux.lds's
  `__ref_stack_chk_guard = __stack_chk_guard`); padding in a code section
  is x86 NOPs, gap by gap, as GNU ld fills it; NOBITS stays NOBITS in the
  middle of a segment. Left: a few symbols at the boundary of an empty
  section are attributed to the neighbouring section other than GNU's
  choice (nm letter D for R, and so on), with the same values.
