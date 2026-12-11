---
slug: bug-cxx17-implicit-converting-ctor-drops-default-args
title: "An implicit conversion through a converting constructor passed none of its default arguments"
track: C++
prio: 95
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. CxsConvertArg's converting-constructor arm built a one-argument cnkConstruct and never filled the constructor's remaining parameters, so `sreal (int64_t sig, int exp = 0)` reached through `x / 2` was called as C(&t, 2) and read exp from a stack word. Explicit construction (`sreal t (12)`) was fine. It now calls CxsDefaults for the parameters after the first. Found in pxx-built gcc cc1: ipa-fnsummary's `(final_time * prob) / 2` got an ASLR-dependent zero divisor, so every input died with Runtime error 200 (division by zero) unless run under setarch -R. Test test/cpp17/converting_ctor_default_args_on_implicit_conversion.cpp covers a binary operator argument, copy-init, return and a by-value argument; old pxx printed 200/0/200 for 300/100/300."
---
