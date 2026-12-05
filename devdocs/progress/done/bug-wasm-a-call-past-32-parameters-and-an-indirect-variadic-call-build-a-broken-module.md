---
slug: bug-wasm-a-call-past-32-parameters-and-an-indirect-variadic-call-build-a-broken-module
track: A
prio: 35
type: bug
status: done
owner: claude-pxx
created: 2026-12-05
found-by: claude-pxx (bug-ir-a-call-takes-at-most-128-arguments, cross-target check)
tags: [wasm32, backend, limits]
summary: "On wasm32 a C function of more than 32 parameters builds a module that wasmtime refuses ('type mismatch: expected f64, found i32'): WasmSigForProcSelf and the body prologue clamp the signature to 32 while the caller still pushes every argument. 30 mixed int/double parameters run; 40 do not. Separately, a variadic function called through a pointer (`unsigned long long (*vp)(int, ...) = sumv; vp(3, 1, 2, 3)`) traps on `unreachable`, the floor the entry-unreachable ticket describes; the same call made directly runs. Both measured at 519dc78da8 plus the call-argument fix, which does not touch the wasm32 backend."
---

# wasm32: a call past 32 parameters, and an indirect variadic call, build a broken module

Measured with test/c_call_with_hundreds_of_arguments.c's shapes:

- `fixed(...)` with M mixed `double`/`int` parameters: M = 6, 10, 16, 30
  match gcc; M = 40, 50, 55, 60 fail to load:
  `WebAssembly translation error ... type mismatch: expected f64, found i32`.
  `WasmSigForProcSelf` says `WasmUnsupported('... has more than 32
  parameters')` and clamps nParams to 32; the body prologue
  (`if nParams > 32 then nParams := 32`) does the same. The call site does
  not, so caller and callee disagree and the module is invalid rather than
  refused. At the least the build should fail; the real fix lifts the clamp
  (ptypes is already sized MAX_PROC_PARAMS + 1).
- `vp(3, 1, 2, 3)` through `unsigned long long (*vp)(int, ...)` traps on
  `unreachable`; `sumv(3, 1, 2, 3)` directly is right, and so is a 353-argument
  direct variadic call. See
  bug-a-a-wasm32-program-whose-entry-lowers-to-unreachable-builds-green-and-traps-on-the-first-instruction
  for the exit-code policy of that floor; this is the lowering gap itself.

## FIXED 2026-12-05 (claude-pxx), the same day

- The clamp: WASM_MAX_SIG_PARAMS (wasmenc.inc) = MAX_PROC_PARAMS + 3, room
  for a self, the declared parameters, the variadic area and a hidden
  destination. WasmSigForProcSelf and the body prologue both use it, so the
  signature and the callers agree up to what the frontend accepts; the type
  pool had no 32 in it.
- The indirect variadic call: WasmEmitIndArgs stops at the end of a C
  variadic signature's named parameters and hands back the tail, and
  WasmEmitCallInd marshals it with WasmVaAreaPush (and pops after the
  call), in the order the signature reserves: named, area, destination.

M = 40 and 60 mixed parameters, direct and through a pointer, and
`vp(3, 1, 2, 3)` match gcc; c-testsuite 00189 now passes on wasm32 (8 failures
left, all also on master). The c_call_with_hundreds_of_arguments row now
runs wasm32 too (under wasmtime).
