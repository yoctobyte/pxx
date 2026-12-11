---
title: "C++17: a base's injected class name without a user constructor"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

CpLookupBases recognised the injected class name only through a constructor
declared under it, so `using allocator::grow;` in a class derived from
data::allocator (no user constructor) failed: "`allocator` is not a
namespace or class" (gcc cp/module.cc, cc1plus). Reported by pxx.
Test: cpp17/using_through_base_injected_name.
