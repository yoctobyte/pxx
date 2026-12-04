---
slug: bug-c-aarch64-returns-a-small-struct-through-x8-where-aapcs64-uses-x0-x1
track: C
prio: 45
type: bug
status: done
closed: 2026-12-04
owner: pxx2
created: 2026-11-23
found-by: feature-c-int128-other-targets-float-and-narrow-modes (claude-pxx), comparing call sites with clang --target=aarch64-linux-gnu -O1 -S
tags: [cfront, aarch64, abi]
blocked-by: []
summary: "On aarch64 a C function returning a struct of 16 bytes or less returns it through a hidden destination in x8. AAPCS64 (and clang) return it in x0:x1 (an HFA in v0..v3) and use x8 only above 16 bytes. pxx calling pxx agrees with itself, but a pxx caller of a clang-built `struct P f(void)` (`struct P { long a, b; }`) reads garbage, and a clang caller of a pxx-built one gets nothing in x0:x1."
---

# aarch64 returns small structs through x8

Measured 2026-11-23. For
`struct P { long a, b; }; extern struct P ext(void); long use(void) { struct P w = ext(); return w.a + w.b; }`
clang emits `bl ext; add x0, x1, x0`. pxx emits `mov x8, x0` (the hidden
destination) before the call and reads the struct back from memory.
`struct W { __int128 v; }` does the same. The callee side mirrors it.

AAPCS64 (the result-return rules): a composite of 16 bytes or less is returned in x0/x1,
an HFA in v0..v3; larger ones are returned via x8. ABIRetViaHiddenDestProc
(abi.inc) is the predicate to look at; ABIA64RecordClass already
classifies the shapes.

Can't be linked and tested on plexus (no aarch64 linker); compare call
sites with clang's -S output, as feature-c-int128-other-targets-float-and-narrow-modes did.

## Fixed (2026-12-04, pxx2)

ABIA64RegRet (abi.inc) answers both sides, as ABIX64SysVRet does on x86-64.
A C-ABI record result that ABIA64RecordClass puts in registers comes back in
x0/x1 (16 bytes or less), or in s0..s3 / d0..d3 (an HFA of float or double):
- **Callee** (symtab.inc EmitProcEpilog, aarch64 arm): load the registers
  from Result. The x8 stash stays unused.
- **Caller**, both C-ABI arms (direct, and the cdecl indirect arm):
  A64StoreRegRetToX9 stores exactly the record's bytes into the
  destination. A 5-byte struct beside a guard byte keeps the guard.

A second defect, measured on the way. After an x8 (over 16 bytes) C-ABI
call, the caller read the result's address from x0. pxx's own callee returns
it there; AAPCS64 does not, and clang's callee left its first argument in
x0, so a 24-byte struct was copied from address 70 (SIGSEGV, at
latest-5a51ba86a9 too). Both arms now set x0 := the destination after the
call.

Not covered: an HFA of long double (q registers) still goes through x8.

Test: c_struct_return_a64_mixed_{pxx,clang}.c, row c_sra64. pxx and clang
objects are linked by pascal26 --link and run under qemu, in both
directions: P, __int128 W, S3, D2 and F3 HFAs, B5, L3 (24 bytes), and two
calls through a function pointer. The expected output is gcc's on the host.
An aarch64 differential over 112 struct, union and return tests (before and
after, run under qemu) shows no other change.
