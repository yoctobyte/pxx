---
slug: bug-ir-a-call-takes-at-most-128-arguments
track: core
prio: 30
type: bug
status: done
owner: claude-pxx
created: 2026-11-28
found-by: pxx2 (Panorama all-pxx program: libxkbcommon 1.13.1 through compdb.py replay)
tags: [ir_codegen, limits]
summary: "MAX_CALL_ARGS = 128 caps a call's arguments ('C call: too many arguments'). gcc has no such limit. libxkbcommon's tests call the variadic test_key_seq with up to 353 (modifiers.c 353, keyseq.c 298, keymap.c 258), so those 3 test programs of xkbcommon's 190 non-library units fail. The library is 75/75. Raising the constant is not the fix: IREmitNode, the recursive expression emitter, holds ten fixed [0..127] arrays (argNodeArr, slotArg, slotIsSse, ...) in every frame, so a bigger bound grows every recursion level. Move the call lowering's arrays out of IREmitNode's frame (a heap buffer per call, or a separate procedure), then lift the bound."
---

# Ir a call takes at most 128 arguments

Found by pxx2 while replaying libxkbcommon. Not started.

## FIXED 2026-12-05 (claude-pxx): four backends, four different limits

Measured first with one generated program (a 353-int variadic call direct and
through a pointer, 200 doubles in a variadic tail, a 60-parameter mixed
int/double call direct and through a pointer), gcc the oracle:

| target | before | cause |
| --- | --- | --- |
| x86-64 | "C call: too many arguments" | IREmitNode's fixed [0..127] call arrays |
| aarch64 | "argument index past the AAPCS64 class vector" | 80-entry class vectors; then, past ~170 arguments, `add/sub sp, #n` with n > 4095 (an illegal instruction) |
| arm32 | "cdecl argument block over 255 bytes" | `sub sp, #imm8`; vstr reaches only 1020 bytes |
| i386 | indirect variadic: "too many call arguments" | vaOrder [0..127] |
| riscv32 | already right | |

Fix:
- x86-64: the twelve per-call arrays in IREmitNode are dynamic
  (TCallIntArr/TCallBoolArr), grown by X64CallArgsCap/X64CallSlotsCap at the
  checks that used to refuse. A frame that lowers no call keeps them nil, so
  IREmitNode's frame lost about 10 KB. Self-compile user time is unchanged
  within noise (30-38 s before, 31-33 s after, three runs each).
- aarch64: the call-side class vectors and the global A64ArgAlign16 grow
  (A64CallVecCap, A64ArgAlignCap); A64SpAdjust emits the `lsl #12` half when
  the block and temps pass 4095 bytes. The callee side keeps its 80, which
  bounds parameters, not arguments.
- arm32: Arm32SpAdjust splits the block into imm8 and imm8<<8 parts (to 4088
  bytes, str's reach); past 1020 a double or float goes through r0/r1. Both
  the direct and the indirect cdecl arm.
- i386: vaOrder grows.
- --os=windows keeps its 127-slot WinCallArg tables and says so.

Test: c_call_with_hundreds_of_arguments, native -O0/-O2, i386, and aarch64,
arm32, riscv32 under qemu; all match gcc at -O0, -O2 and -O3 by hand.

Not covered, and separate: a C DEFINITION still stops at 72 parameters
(MAX_PROC_PARAMS), and wasm32 has its own 32-parameter clamp, which builds a
module that fails validation (bug-wasm-a-call-past-32-parameters-and-an-indirect-variadic-call-build-a-broken-module).

2026-12-05 later: the wasm32 half is fixed too (see that ticket, now in done/); the row runs wasm32.
