---
title: "C++17: a lambda in a class template's default member initializer kept the pattern's closure type"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxtInstantiateFunc0 instantiated a non-static member's initializer with no clone root (CxiOldPS -1). A lambda there declares its closure in the pattern class's scope, so it was never cloned: the instance kept `operator() (D)`. A direct call had no viable operator(), and converting it to std::function stopped in std::function's constructor ('a dependent name outside a template instantiation', _M_not_empty_function). llvm cl::opt's `Callback = [] (const DataType &) {}` stopped every unit that declares a cl::opt (DebugCounter, RandomNumberGenerator, Statistic, Timer, TypeSize, WithColor all compile now). The initializer is now cloned as a body is, rooted at the pattern class's scope mapped to the instance's. Instance members stand for their patterns; unnamed classes are cloned fresh. Still open, and older (frozen 65555147ab fails it too): a class template with a field `std::function<void (D)> Callback;` and `void sc (std::function<void (D)> CB) { Callback = CB; }` called as `o.sc ([] (int x) {...})` stops in the same constructor. Without the field, or with a named std::function argument, it works. Test test/cpp17/lambda_in_class_template_default_member_initializer.cpp."
---
