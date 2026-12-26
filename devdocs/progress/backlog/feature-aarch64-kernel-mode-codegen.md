---
prio: 40
owner: pxx2
---

# aarch64: what a freestanding kernel needs from the C compiler

- **Type:** feature (C frontend, aarch64 backend and assembler)
- **Status:** backlog
- **Opened:** 2026-12-22
- **From:** the Rainyday kernel's aarch64 port (its tickets 0167, 0168)

Rainyday's `kernel/arch/aarch64` is built with clang and lld only. To build
it with pxx (`--target=aarch64 --emit-obj --freestanding`), as its x86-64
kernel is, these are missing (from what the pxx session said on 2026-12-22;
not tried by the kernel side):

1. Inline and `.S` assembly: `mrs`/`msr` of named system registers and of
   the generic form (`s3_0_c12_c12_0`), `msr daifset/daifclr`, `isb`,
   `dsb`/`dmb` with their options, `tlbi`, `dc`, `ic`, `eret`, `wfi`,
   `yield`, `svc`/`hvc`/`smc`, `brk`, `hlt`, `ldtr`/`sttr` (and `b`),
   `ldxr`/`stlxr`, `ldp`/`stp` of q registers, `adrp` with `:lo12:`, `.inst`.
2. `-mgeneral-regs-only`: no FP or SIMD register in generated code (a
   program's values are in them while the kernel runs).
3. x18: a way to keep it out of use (`-ffixed-x18`). Not needed today.
4. Linking a kernel image: a base address of 0xFFFFFFFF80000000, one
   section placed first (the Image header), symbols for the bss's ends.

## Acceptance

`make -C kernel PROFILE=aarch64` with pxx builds an Image that passes
Rainyday's `tools/arm64test.sh`.

## 2026-12-23 (pxx2): item 1, inline asm, mostly done

compiler/casm_a64_sys.inc, every encoding checked against llvm-mc
(test/casm_a64_encodings.s, 115 new lines):
- mrs/msr by name (~90 registers: EL1/EL2 control, timers, GICv3 icc_*,
  id_*, debug) and as s<op0>_<op1>_c<n>_c<m>_<op2>; msr daifset/daifclr/spsel #imm;
- isb, dsb/dmb with every option; tlbi, dc, ic, at (EL1 and the common EL2 ops);
- eret, wfi, wfe, sev, sevl, yield, svc/hvc/smc/brk/hlt, .inst;
- ldr/str (+b/h; offset, pre, post; ldur/stur), ldtr/sttr (+b/h),
  ldp/stp of x/w/q/d/s, ldxr/ldaxr/stxr/stlxr/ldar/stlr (+b/h); sp as base.
c_a64_asm_kernel_forms runs the user-mode-legal ones with operands in qemu.

Still open in item 1: labels and branches (`b`, `cbnz` to a local label),
`adrp` with `:lo12:` (both need relocations from inline asm), cas* (LSE),
and `.S` files for aarch64. Items 2-4 untouched.

2026-12-23 later: labels and branches inside one asm block (`name:`, `1:`
with 1b/1f; b, b.cond, cbz/cbnz, tbz/tbnz), resolved at encode time,
byte-identical to llvm-mc on a 14-word block; c_a64_asm_kernel_forms runs
an ldaxr/stlxr retry loop and a counted loop. A branch out of the block is
still refused.

## 2026-12-23 (pxx2): freestanding objects build; item 2 done

`--freestanding --target=aarch64 --emit-obj` was refused outright:
--freestanding turns on function sections, and the aarch64 writer had no
R_AARCH64_CALL26. Now every internal bl is CALL26 against its callee, and
the runtime-stub b/bl (IREmitCodeCall's CodeRefs, read as x86 rel32 and
counted "stale" before) are CALL26/JUMP26 against the stub's section.
c_link_aarch64 with --function-sections gives the same output.

Item 2: integer code uses no FP/SIMD register (measured with llvm-objdump
on struct copies, zeroing loops, a returned 72-byte struct); float code
under --freestanding is refused, as on x86-64 (asked of the IR, since this
backend's literal pools make a word scan unreliable).

## 2026-12-24 (pxx2): x18 and -mgeneral-regs-only

The backend never allocates x18 (no x18 in a 947-section runtime object or
in c_a64_freestanding_int), so -ffixed-x18 is accepted as already true.
-mgeneral-regs-only is accepted on aarch64 with --freestanding (it was
refused as x86-64 only). Open: kernel link layout, adrp :lo12:, branches
out of an asm block, cas*, .S files.

## 2026-12-24 (pxx2): adrp / adr / ldr = and :lo12: in inline asm

`adrp xD, sym` (and adr, `ldr xD, =sym[+N]`) loads the global's WHOLE
address from a literal (the backend's own ldr-literal form, patched by
EmitGlobRef at replay), and `:lo12:sym` reads as 0, so the usual pair gives
the same sum. Code that uses the page alone (masking, page tables) would
differ; a real ADR_PREL_PG_HI21/ADD_ABS_LO12_NC pair needs those relocations
in the exe writer, the object writer and the linker. Row c_a64_asm_adrp_lo12.
Open: kernel link layout, branches out of an asm block, cas*, .S files.

## 2026-12-24 (pxx2): LSE atomics

cas/swp/ld<op>/st<op> (add clr eor set smax smin umax umin), with the
orders a/l/al and the b/h sizes, in inline asm. 27 lines added to
test/casm_a64_encodings.s, all 235 equal llvm-mc -mattr=+lse. ldaddal and
casal run in qemu. Open: kernel link layout, branches out of an asm block,
.S files, real page relocations for adrp.

## 2026-12-24 (pxx2): .S files

`--target=aarch64` takes .S/.s: gasfront.inc's directives, expressions,
macros and sections, with the instructions through casm_a64.inc and an
EM_AARCH64 object with RELA relocations (JUMP26, CALL26, CONDBR19, TSTBR14,
ADR_PREL_LO21, LD_PREL_LO19, ADR_PREL_PG_HI21, ADD_ABS_LO12_NC, the
LDSTn_ABS_LO12_NC, ABS64/32/16, PREL64/32). A branch to a local label of its
own section is resolved. `ldr Rt, =expr` is a mov when one mov builds the
value, else a literal (merged, as llvm-mc) written at .ltorg/.pool or at the
end. `#expr` is worked out by gas's evaluator; .align is a power of two,
.word four bytes, .xword/.dword eight; .arch/.cpu are ignored.

New in the encoder (inline asm too): ret/br/blr, movz/movk/movn, mov of
any one-instruction immediate, udiv/sdiv, sp in add/sub/mov, the shifted
imm12, bic/bics/orn/eon, shifted registers for the logical ops,
register-offset ldr/str (lsl, uxtw, sxtw, sxtx), hint, and the
mdcr/pmcr/pm* system registers.

All six of Rainyday's kernel/arch/aarch64/*.S (boot, entry, fpu, memcpy,
uaccess, vdso) assemble to sections and relocations identical to clang's.
Rows: tools/check_gas_a64.sh (test/gas_a64_kernel.S against clang) and 37
lines more in test/casm_a64_encodings.s (272 against llvm-mc). Open: kernel
link layout, branches out of an inline asm block.

## 2026-12-24 (pxx2): address initialisers; the kernel's units compile

A `--freestanding` aarch64 object refused every file-scope initialiser that
holds an address (`int *p = &g`, function-pointer tables, `{&h, &h}`): they
were start-up stores. The writer, x86-64's body, already writes baked
addresses as R_AARCH64_ABS64. Only cparser's placement gate left aarch64
out. Row c_a64_freestanding_addr_init.

With that, all 135 units of Rainyday's aarch64 kernel (its 129 C files and
6 .S) compile with pxx --target=aarch64 --freestanding. What is still in the
way of the link and the Image:

1. Addresses are 32-bit absolutes: the C backend loads a global's address
   as movz/movk (MOVW_UABS_G0_NC/G1_NC, 8820 pairs) or a 32-bit literal
   (ABS32, 12493). A kernel at 0xFFFFFFFF80000000 needs them PC-relative
   (adrp + add/ldr :lo12:, as clang's -mcmodel=small), or 64-bit.
2. pxx --link for aarch64 takes ABS64/32, PREL32, MOVW_UABS and
   JUMP26/CALL26 only: the .S files also need ADR_PREL_PG_HI21, ADD and
   LDSTn_ABS_LO12_NC, ADR_PREL_LO21, LD_PREL_LO19, CONDBR19 and TSTBR14.
3. The image layout: .head.text first, base 0xFFFFFFFF80000000, and the
   script's symbols (_etext, __data_start, _image_size, the _pe_* sizes).
4. -fstack-protector-strong is x86-64 only (built without it here).

## 2026-12-24 (pxx2): the link takes hand-written code's relocations

pxx --link for aarch64 now applies ADR_PREL_PG_HI21, ADR_PREL_LO21,
ADD_ABS_LO12_NC, LDST8/16/32/64/128_ABS_LO12_NC, LD_PREL_LO19, CONDBR19,
TSTBR14, ABS16 and PREL64, with range and alignment checks. Row
c_link_a64_asm: a .S with each of them linked with C and run under qemu
(clang's object of the same .S gives the same output). Item 2 of the list
above is done.

## 2026-12-24 (pxx2): item 1 scoped (the 32-bit addresses)

Three address forms in the aarch64 backend (elfwriter.inc's note at
"WHAT THE BACKEND ACTUALLY EMITS"):

- EmitGlobRef: `ldr wD, [pc+8]; b .+8; .word` (ABS32), 23 sites in
  ir_codegen_aarch64.inc, through the shared EmitGlobRef of emit.inc.
- DynCall: movz+movk (MOVW_UABS_G0_NC/G1_NC), the external calls.
- EmitDataRef and ProcAddrFix: 8-byte literals (ABS64): already fine.

Plan: one helper for the first, `adrp xD, X; add xD, xD, :lo12:X` (8
bytes, no literal; ADR_PREL_PG_HI21 + ADD_ABS_LO12_NC in an object, both
fields patched by the executable writer), with a GlobFix flag beside
GlobFixHiLo (riscv32's lui/addi pair is the same shape). The 23 sites
call the helper instead of spelling the literal. DynCall gains movk G2/G3
(or becomes adrp+add too). Then every aarch64 row and the dropbear and
nilpy aarch64 runs, since it touches every global access.

## 2026-12-24 (pxx2): globals by adrp + add

EmitLoadGlobAddrA64 is `adrp xD, X; add xD, xD, :lo12:X` (GlobFixHiLo on
the fixup), and the 21 sites that spelled the 4-byte literal call it. The
executable writer fills both fields (PatchA64AdrpAdd), an object carries
ADR_PREL_PG_HI21 + ADD_ABS_LO12_NC, and pxx --link applies them. A global
is reached from anywhere within 4 GiB of the code, so a kernel at
0xFFFFFFFF80000000 can address its own .data and .bss, and every access
is a word shorter. Two hand-counted branches stepped over the old three
words (the signal handler's hook load, the TLS base) and were
re-counted. test-aarch64 passes on seven (job 20261224-165123-4096, with
frank's unrelated Random row left out).

Still 32-bit: inline asm's adrp/ldr = (a literal, casm_a64.inc) and
DynCall's movz/movk (one pair per external call).

## 2026-12-24 (pxx2): THE PXX-BUILT AARCH64 RAINYDAY KERNEL BOOTS

All 135 units compiled by pxx (--emit-obj --freestanding, without
-fstack-protector-strong), linked by `pxx --link`, boot on QEMU virt
(cortex-a57) to the same "no initramfs" halt as the clang+lld kernel:
banner, device tree, image at 0x40200000, 492 MiB free, command line.

What it took, after the adrp + add globals:
- external calls: the GOT slot by adrp + add too (EmitExternalCallA64 and
  `@extern`), ADR_PREL_PG_HI21 + ADD_ABS_LO12_NC in an object; no
  movz/movk left. tools/reloc_resolve_check.py resolves 275/277 (its aarch64
  run SKIPs on its layout question, before this change as well).
- a .bss reference after a dropped hole (an extern array's slot) was not
  remapped in the aarch64 object writer: vm.c's early_used pointed past
  vm.o's .bss into timer.o's, early tables were handed out twice, and the
  UART's iomap went to RAM after two lines. Found by linking mixed pxx and
  clang objects with lld (one unit at a time, then a minimal failing set:
  dtb, timer, vm) and a qemu gdb-stub watchpoint. Test row:
  c_a64_bss_hole_addends + tools/check_bss_addends.sh.
- `pxx --link --freestanding` on aarch64, with --image-base:
  .head.text as the HEAD kind (first, whatever the object order; a GC
  root), .rodata from a page (_etext) and _end on a page on aarch64,
  _etext and __data_start defined, and --defsym=NAME=EXPR (symbols and
  numbers with + and -; its names are GC roots and references) for the
  image size and the PE header offsets. Row: a64_kernel_link_head.

The link line Rainyday's arch.mk would use:

    pxx --target=aarch64 --link --freestanding --image-base=0xFFFFFFFF7FFFF000 -e _start \
      --defsym=_image_size=_end-_start --defsym=_pe_entry=efi_entry-_start \
      --defsym=_pe_data=__data_start-_start --defsym=_pe_text_size=__data_start-_start-0x1000 \
      --defsym=_pe_data_size=__bss_start-__data_start --defsym=_pe_data_all=_end-__data_start \
      -o rainyday.elf $(OBJS)

(the base is one page below KERNEL_VMA: pxx's image keeps its ELF headers in
the first page, and objcopy -O binary starts at the first section.)

Not yet: the stack protector on aarch64 (Rainyday's CFLAGS ask for
-fstack-protector-strong; built without it here), an initramfs boot and
archtest's machines (UEFI, GICv3, SMP), and external calls between a
kernel's own units still go through a GOT slot (x86-64 objects rewrite them
to a direct call).

## 2026-12-24 (pxx2): -fstack-protector-strong on aarch64

The global guard (aarch64's default in gcc and clang, so no
-mstack-protector-guard=global needed): the canary stored at body entry by
adrp + add + ldr through x9/x10, checked before `mov sp, x29` on every
return, __stack_chk_fail called on a mismatch. The strong rule is shared
with x86-64 (the same five functions in c_stack_protector_strong_rule.c).
Rows c_ssp26_a64, _a64_o3, _a64_rule. Rainyday's aarch64 kernel built
with its own CFLAGS (canary.c and the EFI stub with -fno-stack-protector)
boots as before.

## 2026-12-24 (pxx2): position-independent code for the EFI stub

Rainyday's EFI stub runs at the firmware's load address before any
relocation, so its code may only use PC-relative addresses.
- An external CALL in an object is `bl sym` + three nops with CALL26 (as
  x86-64's `call rel32`); the GOT slot stays only for `&extern_fn`.
- A data address (string literals, the runtime's sys_write messages,
  inline asm's `ldr xD, @data`) is adrp + add (EmitLoadDataRefA64 in
  emit.inc, FixupHiLo) instead of an 8-byte ABS64 literal.
efi_stub.o and efi_acpi.o have no ABS64 left in their code. The kernel
boots through QEMU_EFI.fd (virt,acpi=off, cortex-a57, smp 2) at
0x5c200000, with the Image padded to __bss_start - _start (Rainyday's
arch.mk does that).

Still absolute: `@proc` / `&function` (ProcAddrFix, an 8-byte literal
against .text; dce.inc reads those fixups in several places). The stub
takes no function's address.

## 2026-12-24 (pxx2): size, and -O3 under --freestanding

Rainyday's kernel by pxx: .text 7.4 MB against clang -O2's 1.0 MB, and -O
levels made no difference. Measured on net/nft.o (446 KB, clang 59 KB):
- EmitLoadImmA64 put every value outside 0..65535 in an inline literal
  (`ldr; b; .quad`), every negative frame offset among them. Now movz/movn
  + movk.
- A local or value parameter near x29 is one ldur/stur, not an immediate,
  an add and the access; A64FrameAddr9 is one sub/add immediate.
- A constant right operand skips the push/pop staging at every level (it
  was an -O3 arm).
- IR_JUMP_IF_FALSE on a compare: `cmp; b.!c` instead of `cmp; cset; cbz`.
nft.o 446 -> 216 KB; the kernel's .text 7.4 -> 3.6 MB. Boots directly and
by UEFI.

A bug from a939a71553: EmitCallProc had no aarch64 (or arm32) arm for an
external, so the stack protector's call to __stack_chk_fail in a
--freestanding object fell through to the x86-64 sequence: x86 bytes in
aarch64 code, run on a detected smash. Its `xmm` text also made -O3 refuse
111 kernel objects as "float arithmetic". Both gone; the kernel builds and
boots at -O3 (.text 4.0 MB). Row c_ssp26_a64_failcall.

Still bigger than clang: operands are staged through the stack (push x0,
evaluate, pop), and call arguments go through temps.
- Later the same day: one-word `bl` for external calls in objects, cmp/cmn
  and `and` immediates, plain integer arguments loaded into their register,
  a pure-left symbol right without staging, lsl for array indexing, the
  stack protector slot by ldur/stur. Kernel .text 3.0 MB; nft.o 181 KB.
  Left: each call argument still goes through a 16-byte stack slot, and a
  non-pure left operand is pushed around the right.

## Next: stack frames (Rainyday ports, 2026-12-24, on a0fbc6a04f)

No miscompile at either level: twelve boot machines, 157 of 159 units
(two time limits). But frames are big: summed over the kernel's 4287
functions with a frame, 440,320 bytes at the default level and 682,672 at
-O3; deepest measured stack use clang 4800, pxx default 8176, -O3 10240
bytes. A 16 KiB kernel stack overflowed at -O3 (their send path, fixed on
their side). Worth measuring where frame bytes go: every local gets its own
slot (no slot sharing between disjoint scopes), the 16-byte argument temps
and expression pushes, and -O3's spill/save areas.

Speed after the size batches (Rainyday ports, 8a5c0edc30, default level):
nfttest 140 s, 142 s at a0fbc6a04f, clang 77 s; Image 3.37 MB (clang 1.24).
The size work did not buy time. Next lever for speed: keeping locals in
registers below -O3 (every local is a frame slot, read and written per
use), and the operand/argument staging through sp.

First step (2026-12-25): a C block's locals give their frame slots back at
the closing brace (ParseCBlockAST, CFramePeak), as gcc and clang reuse
them. net/nft.o frames summed: 15,970 -> 14,594 bytes; expr_parse 1088 ->
560. Next: argument and expression temps.

2026-12-26 (pxx2): two small ones. A parameter's frame slot in the
prologue is one `sub x8, x29, #k` (A64FrameAddr8; it was `mov x9, #-k;
add x8, x29, x9`, two or three words), on the C, positional and stack
paths. An unchecked `x + k` / `x - k` with k in -4095..4095 is one
add/sub immediate, no x1. 39 C tests run under qemu-aarch64 print what
the x86-64 build prints (the three that differ did before: char is
unsigned there, and two need a host link); 31 Pascal programs unchanged.
Still the big one: call arguments staged through 16-byte sp slots.
