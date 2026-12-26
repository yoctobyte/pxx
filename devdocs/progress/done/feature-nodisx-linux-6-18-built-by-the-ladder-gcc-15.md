---
slug: feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
title: "Nodisx: Linux 6.18 built by the ladder's gcc 15.2 with pxx's as and ld"
track: nodisx
prio: 55
type: feature
status: done
created: 2026-12-25
found-by: Pixx (Nodisx ticket 0012)
owner: pxx2
blocked-by: []
summary: "The reason Nodisx needs gcc: build a Linux 6.18 kernel with the gcc 15.2 of the pxx ladder (pxx -> 4.7.4 -> 4.8.5 -> 14.3 -> 15.2), still with pxx's as, ld and ar."
---

The ladder (tools/nodisx/gcc47, gcc48, gcc14, gcc15; tickets in done/)
ends in a gcc 15.2.0 whose assembler, linker and archiver are pxx's
(gcc47/as.sh, ld.sh, pxx ar). It builds and runs gcc's smoke programs.
It has never built a kernel.

Expected blockers, most likely first, all on pxx's side, not gcc's:

- ld: the kernel's linker scripts (vmlinux.lds: SECTIONS with expressions,
  PROVIDE, ASSERT, KEEP, alignment, /DISCARD/), `-r` partial links of
  built-in.a, --whole-archive, --build-id, -z options.
- as: kernel asm (.pushsection/.popsection, .altinstructions,
  __ex_table, .macro-heavy entry code, CFI directives, -Wa options).
- host tools: objtool, modpost, kallsyms, sortextable (they are host C,
  built by the same gcc; elfutils/libelf for objtool).
- the build scripts themselves: bash, GNU make 4, perl in a few places,
  bc for timeconst.

Plan: x86_64 defconfig of 6.18 with the ladder's gcc as CC and HOSTCC;
first record what fails (make -k), then fix in pxx's as/ld one class at a
time. A tinyconfig first may be faster to a first boot under QEMU.
Measure peak memory and wall time, as for the rungs.

## First runs (2026-12-25, seven, tinyconfig, make -k -j4)

Setup: the ladder's gcc 15.2 installed by tools/nodisx/gcc/install.sh
(self-contained, build tree hidden), CC=that gcc, LD=its libexec ld, AR=pxx
ar, HOSTCC=host gcc for now.

- Kconfig refuses the assembler and linker unless `as --version`/`ld
  --version` print a GNU-looking line (scripts/as-version.sh,
  ld-version.sh): "Sorry, this assembler is not supported". Wrappers that
  print "GNU assembler (pxx gasfront) 2.42" / "GNU ld (pxx --link) 2.42"
  get past it. To do: pxx's as.sh/ld.sh say so themselves.
- `make tinyconfig` without ARCH= gives an i386 kernel (pxx's as is 64-bit
  only for gcc's output): use ARCH=x86_64.
- x86_64, first run: 490 CC, 329 objects failed. By class: .pushsection
  (89), `>` on a forward label difference (74, ALTERNATIVE's .skip
  padding). Both fixed in pxx's gas front end (a section stack; label
  differences read before they are known are taken from the previous pass
  and the pass repeats until they settle; test/gas_pushsection_and_
  alternative_padding.s against gcc).
- After that, 299 objects fail; the next classes: .irp (25), inline asm
  instructions the C front end's template check does not know (xrstors64,
  verw, rdgsbase, monitorx, lsl, lar, outsl, `ds` prefix; %db7), `type=1`
  trailing text in an expression (10), .octa (2), %xmm/%ymm in an
  expression (3), a `0x...U` number (1), `ljmpl $sel,$off` in 64-bit (1),
  an instruction in .rodata (1). Not reached yet: the link.
- Second batch: .irp/.irpc, `name:vararg` and `name=value` macro
  arguments, .ifc/.ifnc/.ifeqs/.ifnes/.ifb/.ifnb/.ifge/.ifgt/.ifle/.iflt,
  and xsaves/xrstors(64), rd/wr fs/gs base, verw/verr, lsl/lar, %dbN,
  outs/ins, monitorx/mwaitx, serialize, wbnoinvd, rd/wrpkru, vmcall,
  vmmcall, a lone segment prefix (tests gas_irp_irpc_and_nested_rept.s,
  gas_linux_system_instructions.s against gcc). Each object shows only its
  first error, so the counts shift: next .purgem (26), .octa (3), movnti,
  `ds` before an instruction on the same line, `0x...U` numbers, an
  operand `(%rax) %edx`, %xmm/%ymm in an expression.
- Third batch: .purgem, .octa (128-bit hex), movnti, a segment prefix
  before an instruction (`ds call *%rax`), endbr64/endbr32; .size now
  written as st_size (objtool found every call "intra-function" with size
  0 functions: 260 warnings, each fatal); tools/nodisx/ar thin archives
  (`ar cDPrST`, nested thin archives flattened, `ar mPiT`), checked
  against GNU ar's listing and index and a GNU ld link. Now 13 objects
  fail, each on one assembler gap: `0x...U` numbers (2), %xmm/%ymm in an
  expression (3), `(%rax) %edx` and `  %rdi` operand forms, `0
  unwind_hint=1` (keyword argument after a positional one, blank-
  separated), ljmpl in 64-bit (reboot.c), pushq in .rodata (realmode
  trampoline), vmovq, emms, `(% rip)` with a blank. Not reached yet: the
  vmlinux link (pxx's ld and the kernel's linker script).
- Fourth batch: macro arguments split at blanks as gas does (with or
  without commas, never inside parentheses or quotes, not beside an
  operator), parameter lists split the same way (a default with blanks),
  a macro or .rept body line split into statements at `;` (an argument
  may bring several), register aliases (`X0 = %xmm4`, rotated), C number
  suffixes (0x...U), `.if \reg == %rsp`, `0 :`, `(% rip)`, instructions in
  a data section, `ljmpl *mem`. Every object but three now assembles:
  blake2s-core, sha256-avx, sha256-avx2 need AVX (VEX encoding: vmovq,
  vpshufb...), which pxx's as does not have.
- objtool still refuses entry_64.o: "unexpected relocation symbol type in
  .rela.discard.func_stack_frame_non_standard: 0" (a relocation against a
  local NOTYPE label, where gas uses the section symbol), and warns about
  head_64.o "unreachable instruction" at verify_cpu, sev_verify_cbit.
- The links are reached: pxx --link refuses realmode.elf (`.header`, a
  linker script) and vdso64.so.dbg (`.note.Linux`). Next: linker scripts
  in pxx's ld, then -r partial links and vmlinux.
- `.type NAME STT_FUNC` (linkage.h's spelling) was ignored, so entry_64's
  functions were NOTYPE and objtool refused them; fixed, with emms
  (fpu/core.o). tools/nodisx/ld does `ld -r` now (vmlinux.o's form): on
  kernel/, mm/, fs/, init/ built-in.a its output has the same symbols,
  relocation count and section bytes as GNU ld -r
  (feature-nodisx-a-kernel-linker-for-the-ladder).
- Fifth batch: the AVX/AVX2 integer set (VEX, from the SSE tables),
  vprord/vpermi2d (EVEX), rorx; `.code64` in an i386 object (realmode's
  trampoline); a plain imm32 in 64-bit code is R_X86_64_32 as gas makes
  it (32S only for displacements, REX.W immediates and push); `.incbin`;
  as.sh passes --32 on (it made realmode's 16-bit objects ELF64). With
  tools/nodisx/ld as LD: every object assembles, realmode.elf and the vDSO
  link, vmlinux.o links (ld -r). Next: vmlinux by vmlinux.lds ("the layout
  does not settle").
- Sixth batch, 2026-12-26: bzImage builds. gcc 15.2 (the ladder), pxx's
  as (tools/nodisx/gcc47/as.sh), ar and ld (tools/nodisx/ld) do the whole
  tinyconfig x86_64 build: vmlinux (GNU ld's image but the build id),
  the vDSO, realmode, compressed/vmlinux (-pie), setup.elf, bzImage
  (seven job 20261226-010910-ef00, 672768 bytes, protocol 2.15). gas
  gained .code16gcc, lcallw *mem, rep/66 prefix order, local commons at
  the end of .bss, pc-relative differences in instructions and bytes,
  `.balign N, 0x90` as nops, PC32 for .code32 branches, absolute symbols.
- It boots. A second tree (tinyconfig + PRINTK, TTY, SERIAL_8250_CONSOLE,
  EARLY_PRINTK, BINFMT_ELF, BLK_DEV_INITRD, a built-in initramfs whose
  /init is assembled by pxx and linked by tools/nodisx/ld) built the same
  way boots in qemu-system-x86_64 to "Run /init as init process" and the
  init's line on ttyS0 (seven job 20261226-011621-ffd4, 869376 bytes).
  Power off is not there without ACPI; it halts.
- Done, 2026-12-26: the full PC config (x86_64_defconfig + pc.config,
  about 4000 objects) builds on site with a gcc 15.2 rung rebuilt with
  HAVE_GAS_HIDDEN, pxx's as, ld, ar, nm, objcopy and the replayed
  generators, and boots in qemu to its init (feature-nodisx-linux-recipe,
  seven job 20261226-132046-d2b8: 28:31 at 8 jobs, 1.41 GB).
