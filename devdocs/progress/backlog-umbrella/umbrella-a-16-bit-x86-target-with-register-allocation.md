# umbrella: a 16-bit x86 target with register allocation (Linux's setup fits and boots)

Owner decision, 2026-12-29 (relayed by poke):

- A 16-bit x86 target. It does not have to be complete.
- Register use is the main work: 16-bit first, then i386, which is part
  of the same plan.
- No native 16-bit int. C's int and pointers stay 32 bits, as under
  gcc -m16: 32-bit code with the 66/67 prefixes, running in real mode.
- Not needed: far pointers, DOS output, segment models.

**Goal:** Linux's 16-bit setup (arch/x86/boot/*.c) compiled by pxx, within
setup.ld's `ASSERT(_end <= 0x8000)`, and booting in QEMU. realmode/rm next.
Parent: rainy-day/goal-linux-compiled-entirely-by-pxx.md, which tracks the
peepholes that led here (its items 2c, 2d).

## The budget (measured 2026-12-29, the disk config, gcc 15)

gcc's own setup.elf has `_end` = 0x4d00 = 19712 bytes:

| part | bytes |
|---|---|
| .text of the 20 C files | 11973 |
| .bss | 4992 |
| .rodata | 1302 |
| .bstext + .header + .entrytext + .inittext + .initdata (the .S files) | 1033 |
| .data, .videocards, .text32, .signature, alignment | ~412 |

Everything except the C code takes 7739 bytes, which leaves 32768 − 7739 ≈
25.0 KB for the C code. This assumes pxx's .rodata and .bss stay close to
gcc's; measure that once all 20 files link.

pxx today, as 32-bit code with no prefixes yet (code bytes, the same flags
as the kernel build plus `--dce --no-nil-check -mpreferred-stack-boundary=2
-fno-pic`):

| state | 14 files | + video-bios, -vesa, -vga | not compiling yet |
|---|---|---|---|
| master 5cdcc8a6e2 (morning) | 42844 | (refused) | 6 files |
| + 32-bit-constant ops, immediates (1d069cae29) | 35491 | | |
| + compare-and-branch, a local as the right operand, no dead epilogue, one epilogue per function | 31823 | 39289 | cpuflags, pm, video |

So roughly 45 KB of 32-bit code has to become at most 25 KB of 16-bit
code, which also pays for the prefixes. gcc -m16 writes these files in
12 KB. Peepholes will not close that gap; register allocation has to.

## Design

- **One allocator, two encoders.** Register allocation runs on pxx's IR,
  per function, for a target described as data: which registers exist,
  which ones are callee-saved, which ones a call or an instruction
  clobbers. i386 and 16-bit share the description, because the register
  file is the same, only the encoding differs. Nothing in the allocator
  may know about prefixes, so the i386 backend can take it over unchanged.
- **First the locals, then the temporaries.** A scalar local whose address
  is never taken, and that no inline asm or setjmp can reach, lives in
  ebx/esi/edi. A function saves only the callee-saved registers it uses.
  Expression temporaries then use ecx/edx instead of push/pop.
- **The 16-bit encoding is a mode of the i386 emitter.** It is not a pass
  over finished bytes. Each EmitB site can emit the right prefix itself
  only once the emitter's instruction forms are funnelled through a few
  helpers. Today there are about 640 raw EmitB beside EmitAsm386, so that
  funnelling is a sub-ticket of its own.
- **Unprefixed forms where they are safe:**
  - addresses: all setup data is in one 64 KB segment, so `[bp+d]`,
    `[bx]`, `[si]` and `[di]` work as 16-bit addressing (no 67), as long
    as the high words of the registers are zero. header.S does
    `movzwl %dx, %esp`. Check that before relying on it.
  - jumps and calls: rel16 forms (calls within 64 KB).
  - data: 16-bit operations where the value is known to fit (u16 fields,
    byte and word stores).

## Sub-tickets, in order

1. **The size harness, in the repo.** The 20 setup files compiled and their
   `.text` summed, without a Linux build. The objects' command lines come
   from a census tree. Small enough for quick checks; not a regression row.
2. **The last three files compile.** Each one gets a quick-tier row:
   - cpuflags.c: an inline asm operand form the i386 text sink cannot write.
   - pm.c: an inline asm template that defines a local label (i386).
   - video.c: the multi-register constraint `"bdS"`.
3. **i386 register allocation for locals**, with callee-saved registers
   saved only when used. Measured on the 20 files, checked with the
   test-i386 rows (old vs new) and the fixedpoint.
4. **Expression temporaries in registers** (no push/pop around a binop
   whose right side is simple).
5. **The emitter funnel.** The raw EmitB instruction sites go through
   helpers that know the operand and address size. i386 output must stay
   byte-identical.
6. **-m16:** the emitter mode. 66/67 where needed, 16-bit addressing and
   rel16 where safe, `.code16gcc` semantics. Test: small C programs run
   in real mode under QEMU, checked against gcc -m16's results.
6b. **The runtime's data in a freestanding i386 object.** All 20 files:
   .data 5881 and .bss 26108 bytes, against gcc's .rodata + .data 1422 and
   .bss 4992. a20.o alone has 1052 bytes of .bss, most of it unnamed
   runtime slots (exception top, heap state) that the linker cannot merge
   across objects. A freestanding object that uses none of them should
   carry none.
7. **The setup links (nld) and fits.** Then the disk job boots a kernel whose
   setup pxx compiled.
8. **realmode/rm** (arch/x86/realmode/rm, also 16-bit).

## Log
- 2026-12-29 night (branch m16-setup, d6cc66dfef .. 63e09a935c): ALL 20
  setup C files by pxx -m16, setup.ld's own asserts pass (_end 0x7ea0 <=
  0x8000), and the bzImage boots to init in QEMU by BIOS (seven job
  20261229-183458-bf95; gcc control boots too). -m16 text 33900 -> 24208
  (gcc 11973), 32-bit 23932 -> 20273. General i386 size work, no Linux
  source changes: register homes for scalar locals (ebx/esi/edi, priced
  per access), [bp+d] and `enter`, absolute operands as disp16 with
  R_386_16, regparm words stored straight to their slots, simple
  register arguments (constants, frame scalars, addresses), operands
  named in place (fields through pointers, globals' fields, frame
  addresses, `call [glob]`, `cmp [m], imm`, `cmp byte [m], imm`,
  `add [ebp+d], imm` for pointers too), a dropped reload of the slot just
  stored, movsx for the sign-extension idiom on a byte load. Also an ABI
  fix: i386 va_list is gcc's `char *` (it was a 16-byte struct, so a list
  handed to a gcc-built v*() function was misread).
- 2026-12-29 evening (branch m16-setup, 45a7a5c217 and 5f1e1de64a, both
  fixedpoint-verified): the 20 files with `--dce --no-nil-check
  --no-div-check -mpreferred-stack-boundary=2 -fno-pic -mregparm=3` give
  code 23932, .data 1453, .bss 6144. Linked with the tree's asm objects
  under the real setup.ld, every ASSERT passes: _end 0x7ff0. That is in
  32-bit ENCODING. The -m16 prefixes (0x66 operand, 0x67 address) would add
  about 10.5 KB by an objdump count (m16est), so ~34 KB of text against
  gcc's real -m16 text of 11973 and a text budget of about 22 KB. Done:
  DCE shrinks live bodies (unused callee-saved saves, imm8 frames, rel8
  jumps); -fno-pic `call ext` by R_386_PC32; dead result stores before a
  return; scaled-index lea, store-through-pointer, regparm last word in
  its register, byte store/reload, in-memory `x op= k`, xor for zero,
  movsx for the sign-extension idiom, loads through fixed addresses.
  Objects: imports take no .bss, unnamed unreferenced .data runs and GOT
  slots only direct calls name are dropped; `register ... asm("esp")` is
  rewritten like "rsp" (no current_stack_pointer in every object; a read
  was 0); a freestanding main roots no finalizers. The Linux build needs
  `--no-div-check` for the setup (census.py does not pass flags yet).
  Next: step "-m16 mode" -- an encoder pass that inserts the prefixes and
  re-aims branches and fixups (the shrinker's decoder can drive it; jumps
  become rel16), then measure for real; then register allocation, which
  cuts instruction COUNT, the thing the prefixes multiply.
- 2026-12-29 afternoon (branch m16-setup): code 45252 -> 36737 without
  register allocation. -fno-pic externs by symbol (2.2 KB); a 32-bit-typed
  binop with a 64-bit constant stays 32-bit (2.7 KB); a store's value is
  not reloaded by the next statement (0.4 KB); a C int/pointer parameter
  lives in its argument slot (0.8 KB); constant argument pushes, constant
  array indexes, constant stores and symbol+constant addresses (2.4 KB).
  Measured and left for step 3/5: the callee-saved trio (~3.2 KB, needs a
  "used" answer or code moving), rel8 branches (~2 KB, needs code moving),
  the result reload at the shared epilogue (~0.5 KB).
- 2026-12-29 later (branch m16-setup): step 6b mostly done. The setjmp
  stubs recorded no body end, so --dce kept them in every object (98 bytes
  each). The i386 object writer now drops the .bss nothing in the object
  can reach: the runtime's fixed slots, padding, and small runtime globals
  DCE left unused (ObjBssPlanGapDrops). The 20 files: code 45252, .bss
  10516 (was 26108; gcc 4992, of which boot_params is 4096). What is left
  is about 250 bytes an object of small kept globals; .data is 5881 (gcc
  1422) and not looked at yet.
- 2026-12-29 afternoon (branch m16-setup, off master until the pin): all
  20 C files compile. cpuflags.c (mov to/from cr0, fninit, fnstsw,
  fnstcw), pm.c (asm local labels, `.byte` in a poisoned template, `lcallw
  *m`), video.c ("bdS" read as the first free of b d S, a bare `stosw`,
  `pushw/popw %es`, a one-operand shift). Code: 47192 bytes for the 20.
  Data and bss: see 6b.

- 2026-12-29: ticket written. Measurements above. The named data section
  sub-step for video-bios, -vesa and -vga (code writes the section; it holds
  addresses) is done: i386 objects get `.rel<name>` and section symbols
  (test c_i386_a_named_section_global_that_code_writes).
