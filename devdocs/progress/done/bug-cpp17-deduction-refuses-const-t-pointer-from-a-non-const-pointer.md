---
slug: bug-cpp17-deduction-refuses-const-t-pointer-from-a-non-const-pointer
track: C
prio: 10
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: template argument deduction refused P = const T* against A = int* (or an int array, which decays), so countIf(vals, 5, 10) in cpp_function_templates had no viable function. [temp.deduct.call]/4 allows a qualification conversion; the deduced A's pointee may be more cv-qualified. Fixed in CxtDeduceArg; row cxx_template gains two calls, equal to g++'s symbol."
status: done
---

# Deduction refused `const T*` from a non-const pointer

Found probing `cpp_function_templates` end to end. `template<class T> int countIf(const T *v, int n, const T &limit)` called as `countIf(vals, 5, 10)` with `int vals[5]` failed. The array decays to `int*`, and deducing `const T` against `int` refused, because P's cv must be a subset of A's.

[temp.deduct.call]/4: "If the original P is a pointer type, the transformed A can be another pointer type that can be converted to the deduced A via a qualification conversion." So for a non-reference P that is a pointer, `CxtDeduceArg` now gives A's pointee P's cv before deducing structurally. That yields `T = int`.

## Test

Row `cxx_template` gains two calls, `cq(arr, 3, 10)` and `cq(&ci, 1, 2)`, for `template<class T> int cq(const T*, int, const T&)`. Both give `_Z2cqIiEiPKT_iRS1_`, which g++ emits for the oracle. Built with both fpc and pxx.

The rest of `cpp_function_templates` (sema calling `CxtSpecialize`/`CxtInstantiateFunc` for a template in an overload set) is workstream A's.
