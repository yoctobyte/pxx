---
title: "C++17: `auto **p = e` deduces through every pointer level"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: auto under more than one pointer

gcc rtl-ssa member-fns.inl:

    auto **base = static_cast<access_info **> (obstack_finish (m_obstack));
    return { base, num_accesses };

CxsInit deduced only `auto *`, so `auto **` stayed `ptr(ptr(auto))`. The
array_slice constructor `(T *, unsigned)` then matched nothing ("no viable
function for a call to `array_slice`"). The declared type is now matched
level by level against the initializer (CxsAutoMatch), keeping the cv
written at each level (`const auto **`, `auto *const`).

pair-fusion.cc compiles.

Test: `test/cpp17/auto_under_pointers.cpp` in the `--cxx17` row.
