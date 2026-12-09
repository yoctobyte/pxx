---
slug: bug-cpp17-injected-class-name-not-substituted
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: inside its own template, the parser gives the injected class name X as CtTySpecial(X, -1), meaning X<params>. CxtSubstType treated that as non-dependent and returned it unchanged, so It<int>::self() returned It<>& and the compiler recursed until the stack overflowed. Every libstdc++ iterator and container hits it. A -1 list now counts as dependent and is substituted as the template's own parameter list (CxtOwnArgs), giving the instance for the current context. Row cxx_instantiate covers it."
status: done
---

# The injected class name was not substituted

Reported by frank-user on the way to milestone 2 (vector iterators):

    template <class T> struct It { T *p; It &self() { return *this; } };
    int main() { It<int> i; i.self(); return 0; }

segfaulted the compiler. `It<T> *self()` worked.

The parser gives the injected class name the type `CtTySpecial(tmpl, -1)` ("X means X<params>"). `CxtDependent` said it was not dependent, so `CxtSubstType` returned it unchanged, and the instance's `self()` returned `It<>&`. Sema then looped converting between `It<int>` and that.

Now `CxtDependent` counts a -1 list as dependent. `CxtSubstType`'s ctkSpecial branch substitutes `CxtOwnArgs(tmpl)`: each type parameter as its `CtTyTParam`, each value parameter as a name node (folded by `CxtFoldArg`), packs as expansions. Inside the instantiation of `It<int>` that gives `It<int>` itself, which `CxtInstantiateClass` has memoized.

Not covered: inside a partial specialization the injected name means the specialization's arguments (`S<T*>`), not the primary's parameters. That needs the parser to say which one it means.

## Test

Row `cxx_instantiate`: `Arr &self();` in `template<class T, int N = 4> struct Arr` instantiates to `func() -> ref(Arr)` whose class is the `Arr<int, 4>` instance itself (the value parameter folded too). The other template and bridge rows are unchanged under fpc and pxx.
