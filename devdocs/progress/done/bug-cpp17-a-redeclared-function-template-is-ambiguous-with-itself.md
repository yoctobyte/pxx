---
slug: bug-cpp17-a-redeclared-function-template-is-ambiguous-with-itself
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: a function template declared and then defined (template<class R> void f(R); template<class R> void f(R a) {}) was ambiguous with itself. The parser makes two decls, lookup finds both, and they tie. libstdc++ declares every algorithm in bits/algorithmfwd.h first, so std::sort(arr, arr + 3, gt) failed (reported by pxx2). CxoResolve now lets a redeclared template compete once, as the declaration with the definition. Row cxx_template covers it."
status: done
---

# A redeclared function template was ambiguous with itself

pxx2 reported:

    #include <algorithm>
    static bool gt(int a, int b) { return a > b; }
    int main() { int arr[3] = {1,3,2}; std::sort(arr, arr + 3, gt); return arr[0] - 3; }

failing with "ambiguous for a call to `sort`". The suspect was the pstl overload `sort(ExecutionPolicy&&, RAIter, RAIter)`, but deduction already rejects it: RAIter would be both `int*` and `bool(*)(int, int)`. The real cause shows with no library at all:

    template <class R> void s1(R);
    template <class R> void s1(R a) { }
    int main() { s1(1); return 0; }

was ambiguous too. `bits/algorithmfwd.h` declares `sort(_RAIter, _RAIter, _Compare)`, and `bits/stl_algo.h` defines `sort(_RandomAccessIterator, _RandomAccessIterator, _Compare)`. These are two template decls that lookup returns together and that tie in every comparison.

## Fix

`CxoResolve` first marks candidates that redeclare an earlier one (`CxoSameTemplate`): the same name, scope, template parameter kinds and packs, and a function type equal position by position. `CxoTypeEqPos` compares template parameters by depth and index, and `CxoNodeEqPos` compares decltype and value-argument expressions, with function parameters by position. The declaration whose pattern has the body is kept, so `CxtInstantiateFunc` finds the definition.

Linking the two decls in the parser (CtDPrev, as out-of-line members are) would be the fuller fix. This one keeps overload resolution right regardless.

## Test

Row `cxx_template`: `rd` declared as `template<class R, class C> int rd(R, R, C)` and defined as `template<class Iter, class Cmp> int rd(Iter, Iter, Cmp)`. Called as `rd(arr, arr + 2, 3)`, it resolves to the definition and gives `_Z2rdIPiiEiT_S1_T0_`, as g++ does. Built with fpc and pxx.
