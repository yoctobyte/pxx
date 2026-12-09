---
slug: bug-cpp17-a-dependent-qualifier-stays-dependent-after-instantiation
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: `return nt<T>::d;` in a function template failed in every instantiation with 'a dependent name outside a template instantiation'. CxiNode substituted the qualifier type (CtNType2) but left CtNQual at -2, which sema refuses. Once the substituted qualifier is a class or enum, CtNQual is now its scope. This blocked std::sort at <bit>'s __bit_width (__int_traits<_Tp>::__digits). Row cxx_instantiate covers it."
status: done
---

# A dependent qualifier stayed dependent after instantiation

    template<class T> struct nt { static const int d = sizeof(T) * 8; };
    template<class T> int bw(T x) { return nt<T>::d; }
    int main() { return bw(1) - 32; }

failed with "a dependent name outside a template instantiation (at `d`)". libstdc++ hits this in `<bit>`'s `__bit_width` (`__gnu_cxx::__int_traits<_Tp>::__digits`), which `std::sort` reaches through `std::__lg`. That was pxx2's std::sort program once its ambiguity was fixed.

`CxiNode` clones a name with a dependent qualifier (`CtNQual = -2`) by substituting `CtNType2`, as its header says. Nothing then turned the now-concrete type into the scope to look in, and sema refuses -2.

## Fix

In `CxiNode`, when the substituted `CtNType2` is no longer dependent and is a class or an enum, `CtNQual` becomes that decl's inner scope, the same as a written non-dependent qualifier.

## Test

Row `cxx_instantiate`: `bw<int>`'s body dumps `name d (qualified) -> var int const`. The previous code leaves `(dependent qualifier) -> unresolved`. End to end: the a3.cpp to al.cpp repro programs, built with the new compiler.
