---
slug: bug-cpp17-function-type-with-a-parameter-pack-never-matched
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: a partial specialization on a function type with a pack (template<class R, class... A> class Fn<R(A...)>, std::function's) was never chosen, so Fn<int(int, char)> instantiated the empty primary (frank-user). CxtDeduceType required equal parameter counts for function types; a trailing pack of parameters now takes the rest. Row cxx_partial_spec covers it."
status: done
---

# A function type with a parameter pack never matched

    template <class S> class Fn;
    template <class R, class... A> class Fn<R(A...)> { public: Fn() {} int n() { return sizeof...(A); } };
    Fn<int(int, char)> f; f.n();

gave "`Fn` has no member `n`"; g++ returns 2. `CxtDeduceType`'s function-type case compared parameter counts first, and `R(A...)` has one parameter, the pack, against `int(int, char)`'s two.

## Fix

When P's last parameter is a pack of a template parameter, the parameters before it deduce pairwise and the pack's slot takes the rest of A's parameters as a list (`CxtDedPack`), as `CxtDeduceArgs` does for template argument lists. A has to have at least the parameters before the pack.

## Test

Row `cxx_partial_spec`: `Fn<int(int, char)>` and `Fn<int()>` choose `Fn<R(A...)>`. They give `_ZN2FnIFiicEE2idEii` and `_ZN2FnIFivEE2idEii`, as g++ does.
