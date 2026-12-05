---
slug: feature-p-an-implicit-conversion-operator-applies-to-a-call-argument
title: "A user `operator :=` does not convert a call argument"
track: P
prio: 60
type: feature
status: backlog
owner: ""
found-by: claude-pxx
created: 2026-12-05
tags: [operators, overloads, fpc-corpus]
blocked-by: []
summary: "FREE-ROUTINE CALLS DONE 2026-12-05 (claude-pxx); METHOD calls remain. fpc applies an implicit conversion operator to a value/const argument as to an assignment, ranked below every built-in conversion. FPC ppu.pas:299 calls constexp's only visible `tostr(const i: Tconstexprint)` with a LongInt; pxx said `no overload of tostr`. Free calls now take it (MatchProcCall Phase 2d + the wrap in CoerceCharLitArgs); the METHOD overload probe (MatchParamAccepted, pasparser_call.inc) and its argument path do not yet."
---

# A user `operator :=` converts a call argument

## Done 2026-12-05: free routines

- `ParamImplicitOpFor(i, j, aTk)` (symtab.inc): the operator that converts a
  SCALAR argument into record parameter j, when j is by value or `const`
  (a var/out parameter cannot bind the temporary; fpc says "Call by var for
  arg no. 1 has to match exactly"). The lookup is the assignment's own,
  FindOpConvToDest, so widening follows `c := l`.
- MatchProcCall Phase 2d, after every built-in phase: a candidate whose only
  mismatches are such arguments. `pick(7)` with `pick(int64)` and
  `pick(const TCE)` still takes int64, as fpc does.
- CoerceCharLitArgs, the post-selection walk both free call sites run, wraps
  the argument in the operator call.

Test implicit_operator_converts_a_call_argument (fpc 3.2.2; census row over
3000 managed temporaries; -O2, i386, aarch64, arm32, riscv32, wasm32 by hand).

## Left

1. **Method calls.** The speculative method probe asks MatchParamAccepted,
   which does not include the conversion, and method arguments are not walked
   by CoerceCharLitArgs.
2. **A record or class SOURCE** (`operator := (const a: TA): TB` at an
   argument): the kind-only argTypes carry no record id, so
   ParamImplicitOpFor refuses non-scalars.
