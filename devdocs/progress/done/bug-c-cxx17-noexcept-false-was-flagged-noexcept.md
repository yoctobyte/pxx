---
title: "--cxx17: noexcept(false) was flagged noexcept; throw() was not; a hook for the noexcept tail"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx2, fixed by claude-dupwt)

CpParseFuncTail set ctfNoexcept for every `noexcept(...)`, so once
noexcept functions call terminate on an escaping exception (claude-pxx2's
work), a `noexcept(false)` function's legitimate throw would terminate. A
`throw()` specification, which is `noexcept(true)` in C++17, was not
flagged.

## Fix

- `noexcept`, `noexcept(true)` and `throw()` set ctfNoexcept;
  `noexcept(false)` and a dynamic `throw(T)` set nothing. Any other
  `noexcept(expr)` sets the new ctfNoexceptExpr (4) for sema to evaluate
  later.
- CxgFunction emits CxgEhFuncTail(f) at the body's fall-through end when
  EH is on. The hook in cxx_eh.inc returns '' for now; claude-pxx2 fills it
  in to pop the noexcept guard.

## Test

The `--cxx17` row and test/cpp17 parse_basics/parse_cases are unchanged.
The noexcept-to-terminate behaviour gets its own row with claude-pxx2's
lowering.
