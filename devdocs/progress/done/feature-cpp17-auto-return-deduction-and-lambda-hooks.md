---
title: "--cxx17: auto return type deduction; the lambda hooks (cxx_lambda.inc)"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (2026-12-09, raised by claude-pxx2 while planning lambdas)

Sema never deduced an `auto` return type. `return x;` converted to the
placeholder type, so `auto f() { return 1; } ... f() * 2` failed with
"invalid operands to `*` (auto, int)". Every lambda without a trailing
return type depends on this. Lambdas themselves had no sema or emitter
path at all: the parser built the closure class and its `operator()`, and
the rest skipped them.

## Change

- **auto return deduction** (cnkReturn, CxsDeduceRet), from the first
  `return`; later ones convert to it:
  - `auto` decays and drops cv;
  - `auto&` / `const auto&` keep the reference with cv added;
  - `auto&&` gives T& for an lvalue and T&& otherwise;
  - `decltype(auto)` gives T& for a parenthesized or non-name lvalue
    (CxsRetParen records the parentheses before sema folds them).
  - With no value-returning `return`, the type becomes void.
- **Deduction on demand.** Every call takes its result type through
  CxsCallRet, which analyses an undeduced callee's body first (instantiating
  it if it is a template member). CxsFunction now analyses a function once
  (CxsFnDone), and using a function inside its own deduction is an error.
- **Lambda hooks for claude-pxx2's workstream.** The new
  compiler/cxx_lambda.inc (pxx2's from now on) holds stubs:
  - CxsLambda, from sema's cnkLambda case;
  - CxsLambdaCapture(n, d), for a name inside a closure's operator() that
    names an enclosing function's local (CxsInClosure, CxsOuterLocal);
  - CxsLambdaThis(n), for `this` inside a closure (IVal 1 marks the
    closure's own);
  - CxgLambda, from CxgExpr;
  - CxgLambdaInto(n, addr), from CxgInitInto, so `auto f = [..]{..};` builds
    in place.
  Until pxx2's lowering lands, a lambda is the error "lambdas are not
  supported yet".

## Test

test/cpp17/auto_return.cpp is in the `--cxx17` row and equals g++. It
covers `auto`, `auto&`, `const auto&`, `decltype(auto)` on `(g)`, a struct
by value, a void `auto` function, a pointer, and a call before the callee's
body is analysed. It fails on master ("invalid operands to `*` (auto,
int)"). The row, the parse tests and the four eh_* tests are unchanged.
