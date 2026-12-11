---
slug: bug-cxx17-default-arg-overload-resolution-clobbers-outer-call-conversions
title: "Analysing a converting constructor's default argument mid-call clobbered the outer call's conversions"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11; a regression from 2a6a9f9f6e (an implicit converting-constructor call fills its default arguments). CxsCallArgs converted each argument with CxoConvKind[i]/CxoConvDecl[i], the global rows of the last overload resolution. Filling a converting constructor's defaults analyses them on first use, and a default that is itself an overloaded call (`b = pick ()`) ran CxoResolve, which refilled and resized those rows; a zero-argument call freed them, so the next argument's read crashed pxx (39 of gcc's 629 files: coverage.cc, ipa-prop.cc, tree-vect-*.cc, ...). CxsCallArgs now copies the rows before converting. Test test/cpp17/converting_ctor_default_with_overloaded_call_keeps_later_args.cpp: the broken compiler segfaults on it."
---
