---
title: "C++17: a parameter with template parameters only in non-deduced contexts was deduced from"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. [temp.deduct.call]/1: a function parameter whose template parameters all appear in non-deduced contexts takes no part in deduction, and its argument is converted after. llvm's array_pod_sort (Start, End, int (*Compare)(const typename std::iterator_traits<It>::value_type *, ...)) given a captureless lambda failed deduction on argument 3 (the closure is no pointer), so OptimizedStructLayout.cpp:106 had no viable function. CxtDeduce now skips a dependent parameter for which the new CxtDeducibleIn finds no template parameter outside a dependent member type; the closure then converts to the function pointer. OptimizedStructLayout.cpp compiles. Test test/cpp17/parameter_in_only_non_deduced_contexts_takes_a_lambda.cpp."
---
