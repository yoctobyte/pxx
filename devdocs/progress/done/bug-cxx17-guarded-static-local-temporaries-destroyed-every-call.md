---
title: "C++17: a guarded static local's initializer temporaries were destroyed on every call"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "CxgVarDecl wrapped a block-scope static's initialization in `if (!x_cxguard) { ... }`, but the initializer's full-expression temporaries were destroyed after the block, on every pass. From the second call on, they destroyed objects never built: free(): invalid pointer, in cmake's cmListCommand static `std::set<..., std::function<...>> descriptors{ {...}, lambda }`. The temporaries made since the guard opened are now flushed inside it (CxgFlushTemps), for class objects and class arrays alike."
---

Test: test/cpp17/guarded_static_local_destroys_its_temporaries_once.cpp
calls the function three times (g++: `11 2 -1`).

Seen while checking it, and not fixed here: the backing array element of a
std::initializer_list built in that initializer (an AD) gets no destructor
call. That is a leak.
