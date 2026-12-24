---
slug: feature-c-an-over-aligned-local-is-not-aligned
track: C
prio: 15
type: feature
status: backlog
created: 2026-11-15
found-by: measured while fixing bug-c-an-aligned-typedef-member-does-not-align-the-member
tags: [cfront, layout, silent, stack]
blocked-by: []
summary: "A local declared `int l __attribute__((aligned(32)))`, or with an aligned typedef (`al_t l;`, aligned 16), is placed at its plain type's alignment: `&l % 32` is nonzero under pxx, 0 under gcc. Globals and struct members honour both. Up to 16 needs only slot alignment within the 16-aligned frame; above 16 needs gcc-style frame realignment (and rbp addressing that survives it). Matters for SIMD/FXSAVE buffers and DMA descriptors on the stack."
---

## Step 1 done 2026-11-19 (pxx2): aligned(N) up to the frame pointer's alignment

ParseCLocalDeclAST now computes each declarator's aligned(N) with
CDeclAttrAlign over the declaration's type token through the declarator's end.
That covers an attribute on the specifiers, an aligned typedef, and an
attribute after the name or after an array's brackets. The result goes in
AllocMinAlign, which AllocVar's and AllocArray's LOCAL branches now honour (the
BSS branch already did). The three callers reset it afterwards.

On x86-64, where rbp is 16-aligned under SysV, that is every N <= 16:
test/c_aligned_local.c (row c_alocal26) prints 31 like gcc. Before, it printed
5. A differential sweep of 62 standalone typedef/ptr/struct/align/local C tests
is all SAME.

### Still open
- **N > 16 on x86-64** (aligned(32) and aligned(64) locals, and a local of an
  aligned(32) struct type). The slot offset is right but the frame is only
  16-aligned. Options measured against the code:
  (a) gcc's realignment: `and rsp,-N`, plus a separate register to reach the
      stack parameters, because rbp no longer can.
  (b) A hidden pointer into an oversized slot, set at the declaration, with the
      symbol accessed through it. IsRef is honoured only for skParam today
      (36 sites in ir_codegen.inc), so this means teaching the local paths too.
  (c) A front-end rewrite of each use to `(*$al$name)`, the way VLAs get a
      pointer.
- **i386**: ebp is not 16-aligned, so N > 8 has the same problem there. No
  i386 row for that reason.
- aarch64, riscv and the others: not measured.

## Demand measured 2026-11-19 (claude-dupwt): none in the trees we build

Before taking the N > 16 step (frame realignment is a prologue/epilogue
change that touches unwinding and frame walking), a grep of Rainyday's C for
aligned(32/64/128/4096/...) found only struct MEMBERS (ahci.c, virtio_blk.c,
nvme.c: aligned(128..4096) inside per-device structs) and one global
(tsc.c kvmclock, aligned(64)). Both are already honoured. No over-aligned
LOCAL exists there. Left unclaimed until a program needs one; the open
options above stand.

## Step 2 (claude-dupwt, 2026-12-22): 1-D arrays above 16 on x86-64

Option (c), the VLA lowering: a local 1-D array with aligned(N), N > 16, and
no initializer becomes a hidden byte buffer N-1 longer plus a pointer `name`
rounded up into it at the declaration. `$vlasz$name` answers sizeof, and
`&name` is the pointer's value (the &vla fix, d606b1237e). Row:
test/c_an_over_aligned_local_array_is_aligned.c (c_alarr26), same as gcc at
-O0 and -O2.

Still open: an over-aligned SCALAR or STRUCT local (`int l aligned(32)`,
an aligned(32) struct type), an array WITH an initializer, a multi-dim
one, and i386.

## Step 3 (claude-dupwt, 2026-12-22): every local above 16 on x86-64

An entry stub (CEmitFrameAlignStub) aligns the stack and calls the body,
which keeps its ordinary prologue and exits; its rbp is then a multiple of N
and every slot is aligned. CBodyFrameAlign finds N in the body's tokens:
aligned(N), an aligned typedef, or a named struct type. Scalars, structs,
initialized and multi-dimensional arrays all work. Row:
test/c_every_over_aligned_local_is_aligned.c, same as gcc at -O0 to -O3.

Step 2 had a WRONG-CODE BUG, on master from 52cf223c74 until this commit: an
initialized 1-D array went through the pointer lowering too (its initializer
had been consumed before the check), and read garbage. The pointer lowering is
now only the fallback, for uninitialized 1-D arrays.

Still open: a function that is variadic, has parameters on the stack, or
calls __builtin_return_address gets no stub (its scalars, structs and
initialized arrays stay 16-aligned), and i386.

## Step 4 (claude-dupwt, 2026-12-23): stack parameters, variadics, return address

The three things that kept a function from the entry stub read the caller's
frame through the rbp the body saved, which is the stub's: a parameter on the
stack (X64LoadStackParam), the start of the variadic tail, and
__builtin_return_address (0). So every x86-64 C function gets the alignment
now. Row: test/c_over_aligned_locals_and_stack_parameters.c, same as gcc at
-O0 to -O3; the published compiler misaligned 17 of its locals.

Still open: i386, where ebp is only 4- or 8-aligned. No program needs it yet.

## Step 5 (pxx2, 2026-12-24): aarch64

Measured first: on aarch64, c_every_over_aligned_local_is_aligned printed
`misaligned 18`, and the array and stack-parameter tests differed from gcc.
CBodyFrameAlign now also answers on aarch64, and CEmitFrameAlignStub has an
aarch64 form (x16/x17 only: stp; mov x29,sp; and with -N; sub N-16; bl
body; mov sp,x29; ldp; ret). The C parameter spill, the positional one and
va_start read the caller's stack words through the stub's frame ([x29]);
get_pc_addr already did. All four tests are the same as gcc at -O0 to -O3
(rows in test-aarch64). Rainyday's aarch64 kernel still boots, directly and
through UEFI.

Found on the way, a separate bug: a declared float parameter past v7 went
on the stack as the double bits, and AAPCS64 wants the single in the slot's
low four bytes, so 9.5f arrived as 0 (pxx to pxx as well as to gcc). Both
stack halves (direct and indirect calls) now narrow it
(A64EmitSingleToStack). Row c_a64_stack_float_argument.

Still open: i386.
