---
title: "C++17: a braced list to std::initializer_list<E> was not ranked better than other list conversions"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. [over.ics.rank]/3.1: a list-initialization sequence into std::initializer_list<E> is better than one that is not, between sequences of the same form. pxx had no such flag, so for {} the initializer_list constructor and an explicit SmallVector (size_t) (value-initializing the size_t) were both exact standard conversions, and llvm Mustache.cpp:69 `AccessorValue ({})` was ambiguous. TCxoIcs gains IntoInitList, set by CxoListIcs0's initializer_list branch and compared in CxoBetterIcs right after the conversion kind. Mustache.cpp now stops at :665, a structured binding over llvm::enumerate (tuple-like bindings, pxx's lane). Test test/cpp17/empty_braced_list_prefers_the_initializer_list_constructor.cpp."
---
