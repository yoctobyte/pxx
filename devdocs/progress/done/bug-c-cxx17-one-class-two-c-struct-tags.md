---
title: "--cxx17: one class could get two C struct tags when its mangling succeeded only later"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx2, on generic lambdas)

CxgTag named a class's C struct after its mangled type name, or `cxd<decl>`
when mangling failed, and it recomputed that name at every use. A generic
lambda's closure mangled only after the call that instantiates its
operator(). The struct was therefore emitted as `cxd538`, and later uses
named `cxZ4mainvEUlvE_`: two C types for one class, and the C frontend
refused the program. The mangling cause itself is in workstream B's bridge
(sent to claude-pxx).

## Fix

CxgTag memoizes the first tag per class (CxgTagMemo). Whatever mangling
does later, a class keeps one C name for the whole translation unit.

## Test

There is no trigger without pxx2's generic-lambda sema (cxx_lambda.inc);
its generic lambda row covers this once it lands. Everything already in
the `--cxx17` row, plus lam_basics, lam_more and the eh_* tests, still
equals g++.
