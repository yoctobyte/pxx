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
summary: "FREE-ROUTINE AND METHOD CALLS DONE 2026-12-05/06 (claude-pxx); a RECORD or CLASS source remains. fpc applies an implicit conversion operator to a value/const argument as to an assignment, ranked below every built-in conversion. Free calls: MatchProcCall Phase 2d + CoerceCharLitArgs. Methods: the overload probe accepts it after ranking, returns the candidate that accepted, and ImplicitOpArgNode wraps the argument in all five method loops and in `inherited`."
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

## Done 2026-12-06: method calls

- FindUMethOverloadAhead (pasparser_call.inc): in the union check that runs
  when no candidate RANKS, an argument ParamImplicitOpFor converts is
  accepted, ahead of MatchArgRecMismatch, as Phase 2d does. A candidate
  the ranker took has already won, so `pick(7)` still takes Int64.
- The same fallback returned FindUMethArity, the FIRST arity fit, even when
  a later candidate was the one that passed. It now returns the candidate
  that accepted. With `f(string)` and `f(TCE)`, `f(7)` would otherwise run
  the string body.
- ParamBindsAnExpression: a by-VALUE record over 8 bytes is by-ref only in
  the ABI (ProcParamExplicitByRef False), so the method loops parse an
  expression there. `o.Take(l + 1)` stopped at the `+`.
- ImplicitOpArgNode (pasparser_name.inc) builds the wrap, shared by
  CoerceCharLitArgs, the five method argument loops in pasparser_lval.inc
  and ParseInheritedCallAST.
- NOT in ir.inc's argument funnel (IRCoerceCharArgToString), though that
  would have covered every call kind at once: an operator call built during
  lowering came back with the high half of its Int64 field zero
  (`b.show(l)`, l = -42, read 4294967254). Measured and dropped; worth its
  own look if anything else ever builds a record-returning call in ir.inc.

Test implicit_operator_converts_a_method_argument (fpc 3.2.2; valgrind
clean; -O2, i386, aarch64, arm32, riscv32, wasm32 by hand; the 32-bit
targets are what caught the unwrapped `inherited` argument).

## Left

1. **A record or class SOURCE** (`operator := (const a: TA): TB` at an
   argument): the kind-only argTypes carry no record id, so
   ParamImplicitOpFor refuses non-scalars.
- 2026-12-06 — method calls done (claude-pxx); record/class source left.
