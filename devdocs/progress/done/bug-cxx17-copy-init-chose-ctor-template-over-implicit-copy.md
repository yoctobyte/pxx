---
slug: bug-cxx17-copy-init-chose-ctor-template-over-implicit-copy
title: "Copy-initialization from the same class chose a constructor template over the implicit copy/move constructor"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. CxsConvert's class-copy branch (T x = y; T x = std::move (y); by-value arguments) resolved only among the user-declared constructors, so a constructor template such as generic_wide_int's template <typename T> generic_wide_int (const T &) won even though the implicit copy (or move) constructor ties with it as a non-template, and wins. std::swap's _Tp __tmp = std::move (__a) on a default-constructed wide_int went through wide_int_storage (const T &), whose wi::copy read the uninitialized len: pxx-built cc1 crashed in ifcombine (gimple-fold's std::swap (rl_and_mask, rr_and_mask)) at -O2 on test/c_semaphore.c. Now that branch uses the implicit constructor when the class declares no copy or move constructor, as CxsConstructNode already did for direct-initialization. Found by sweeping all 773 test/c_*.c through pxx-built cc1 at -O2/-O3 against a g++-built vanilla cc1. Test test/cpp17/copy_init_prefers_implicit_copy_over_ctor_template.cpp (g++ and new print st-copy, old st-tmpl gw-tmpl)."
---
