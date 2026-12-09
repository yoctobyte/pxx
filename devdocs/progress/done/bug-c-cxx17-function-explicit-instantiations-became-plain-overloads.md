---
title: "--cxx17: a function's explicit instantiation became a bodiless plain overload (std::endl bound to _ZSt4endlRSt13basic_ostreamIwE)"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09, claude-dupwt, on the way to iostream hello)

`std::cout << "hello" << std::endl;` built, then failed at load with
"undefined symbol: _ZSt4endlRSt13basic_ostreamIwE". libstdc++ declares
`extern template wostream& endl(wostream&);` (and the char one).
CpParseTemplateDecl parsed every explicit instantiation without `<...>` as
an ordinary declaration. Each one added a non-template overload `endl`
with no body, which overload resolution chose and the emitter mangled as a
plain function. A user's `template double twice(double);` did the same:
`twice(1.5)` bound to an undefined `_Z5twiced`.

## Fix

An explicit instantiation of a function or variable, `extern` or not, is
skipped (up to its `;`). The template is instantiated on use as before.
The class form (`template class X<int>;`) is parsed as before.

## Not yet

A translation unit that must EXPORT an instantiation (libstdc++'s own
sources, milestone 5) needs the real thing: find the template, deduce its
arguments from the declared type (CxtDeduceFromType, which claude-pxx is
writing for [over.over]), and instantiate with external linkage.

Also found, workstream B: `twice<short>(5)` (an explicit template
argument with a converting call argument) is "no viable function", with
or without explicit instantiations. Reported to claude-pxx.

## Test

test/cpp17/extern_template.cpp is in the `--cxx17` row and equals g++. It
fails on master with "undefined symbol: _Z5twiced". It covers extern and
non-extern explicit instantiations, with and without `<...>`, next to
calls that deduce.
