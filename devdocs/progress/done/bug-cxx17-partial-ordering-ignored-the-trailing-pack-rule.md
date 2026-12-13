---
title: "C++17: partial ordering did not prefer the template without a trailing parameter pack"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxtMoreSpecialized broke a two-way tie only by ref/cv ([temp.deduct.partial]/9). The /11 rule was missing: when still tied, the template without a trailing function parameter pack is more specialized. llvm cl::apply's recursion, `apply (O *, const Mod &, const Mods &...)` beside `apply (O *, const Mod &)`, was ambiguous with one modifier left (CommandLine.h:1317), which stopped every unit that declares a cl::opt (DebugCounter, RandomNumberGenerator, Statistic, Timer, TypeSize, WithColor). Those six now stop later, in std::function's constructor for cl::opt's `Callback = [] (const DataType &) {}`: a lambda in a class template's default member initializer keeps the pattern's closure type. That is a separate gap, and an attempt is saved in ~/pxx-dupwt-helpers/wip/nsdmi-lambda-closure-attempt.diff. Test test/cpp17/partial_ordering_prefers_no_trailing_pack.cpp."
---
