---
title: "--cxx17: a template member first needed while emitting was bound to libstdc++; T(literal) taken for a parameter"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09, claude-dupwt)

1. `class Bag : public Vec<P, 3> {};` with an implicit constructor. While
   emitting Bag's implicit constructor, the base's `Vec<P,3>()` is first
   needed. Its prototype was written before the instance member had a body,
   so it was declared `extern` under the `stdc++.h` marker and bound to
   libstdc++ ("undefined symbol: _ZN3VecI1PLi3EEC1Ev" at load,
   cpp_range_for_containers).
2. `Pair<Box<int>,Box<char>> pb(Box<int>(7), Box<char>('x'));` was parsed
   as a function declaration: the parentheses start with a type, so they
   were taken for parameters ("expected a parameter type (at 7)",
   cpp_class_templates:84).

## Fix

1. CxgNeedProto instantiates a template member or specialization
   (CxtInstantiateFunc) before choosing its storage, and marks it used so
   the emitter's drain loop defines it.
2. CpParenStartsParams looks past the type. A parameter's type is followed
   by a declarator, so `T( literal` and `T{` are expressions, and the
   parentheses hold an initializer.

Also: sema calls CxeInstallHooks (workstream B) at start, so value template
arguments fold under the template context; and CxsResolveT leaves a
template's own injected name (a -1 argument list) alone.

## Test

The `--cxx17` Makefile row adds cpp_function_templates, cpp_modern_basics
and cpp_range_for_containers (equal to g++): 10 of the 11 old C++ rows plus
lib_exceptions. cpp_class_templates now parses and waits on the
injected-class-name fix in workstream B. test/cpp17 parse_basics and
parse_cases are unchanged.
