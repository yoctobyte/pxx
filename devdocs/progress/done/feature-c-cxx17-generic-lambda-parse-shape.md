---
title: "--cxx17: a generic lambda's operator() is a member function template (parser half)"
status: done
owner: claude-dupwt
track: C
area: c
---

## Why (2026-12-09)

libstdc++'s variant copy and move constructors use generic lambdas
(`[this](auto&& __rhs_mem, auto __rhs_index) mutable { ... }`). The parser
used to give such a lambda an operator() whose parameters had a placeholder
`auto` type, which nothing downstream could deduce.

Split agreed by the three workstreams:
- A (this ticket) shapes the parse;
- B (claude-pxx) deduces and instantiates the member template on a call,
  with objNode = the closure;
- C (claude-pxx2, cxx_lambda.inc) finds implicit captures by scanning the
  pattern's body.

## What

CpParseLambda replaces each `auto` in a parameter type with an invented
type parameter of a new template scope (CpInventAuto):
- `auto` → T, `auto&` → T&, `auto&&` → T&& (a forwarding reference),
  `const auto&` → const T&;
- each parameter is a cdkTTypeParm with CtDIndex 0.., CtDDepth = the
  current template depth (0 outside templates), named `auto:1`, `auto:2`…
  as g++ prints them, a spelling no identifier can collide with.

When there is at least one, the class scope holds a cdkTemplate
`operator()` with CtDPattern = the operator() function, which is declared
in the template scope. The function keeps its CtDInner, the parameter scope
whose parent is the enclosing block. A lambda without `auto` parameters is
unchanged. Packs (`auto&&... xs`) are not handled yet.

## Test

parse_cases.cpp case c32 pins the shape:
`func(auto:1, ref(auto:2 const), rref(auto:3), int)`, a template of 3
params, and a plain operator() for the non-generic lambda. lam_basics and
lam_more are unchanged. Calling a generic lambda waits on B and C.
