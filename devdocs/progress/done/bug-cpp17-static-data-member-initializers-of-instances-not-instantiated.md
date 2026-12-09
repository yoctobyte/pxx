---
slug: bug-cpp17-static-data-member-initializers-of-instances-not-instantiated
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: a class template instance's static data member got no initializer (CtDBody -1), so `return nt<T>::d;` in an instantiated function compiled but read 0 (exit 224 for bw(1) - 32; g++ 0). CxtInstantiateFunc now instantiates a static member's in-class initializer on use, and sema's drain calls it for variables as well as functions (a one-line change in cxx_sema, announced to frank-user). Row cxx_instantiate covers it."
status: done
---

# Static data member initializers of instances were not instantiated

After 8e255d04fa resolved `nt<T>::d` to the instance's member, this program:

    template<class T> struct nt { static const int d = sizeof(T) * 8; };
    template<class T> int bw(T x) { return nt<T>::d; }
    int main() { return bw(1) - 32; }

compiled but exited 224 (d read as 0); g++ gives 0. `CxtInstantiateClass` copies a member's decl and type but not a static data member's initializer. Member function bodies are instantiated on use, by `CxtInstantiateFunc` from sema's drain; static members never were. So the emitter saw a const member with no initializer and read its zeroed storage.

## Fix

- `CxtInstantiateFunc(spec)` on an instance's static data member clones the pattern member's in-class initializer under the instance's arguments ([temp.inst]/3: on use). A member without one is not an error: the result is False with an empty `CxtWhy`. A variable whose pattern is not a member variable is left alone.
- `CxsDrain` (cxx_sema, frank-user's file; the change was announced) calls it for `cdkVar` as well as `cdkFunc`.

## Not here

A non-dependent `nt<int>::d` is resolved by the parser to the pattern's scope, so it refers to `_ZN2nt1dE` and does not link when the initializer is not a literal. That is reported to frank-user.

## Test

Row `cxx_instantiate`: `nt<int>::d` has no body before instantiation. After `CxtInstantiateFunc` it has `sizeof(int) * 8`. End to end, a3/a5/al (bw(1) - 32) exit 0.
