---
slug: bug-cxx17-tuple-default-ctor-ambiguous-for-a-non-literal-value-argument
track: C
prio: 30
type: bug
status: done
created: 2026-12-25
owner: unassigned
summary: "std::tuple<int, B<Last + 1>> t; is ambiguous: both 2-element default constructors viable when an element's template argument is a non-literal constant expression"
---

# tuple's two default constructors both viable for B<Last + 1>

    #include <cstdio>
    #include <tuple>
    enum K { First = 0, Last = 2 };
    template <unsigned long N> struct B { int b; };
    int main() { std::tuple<int, B<Last + 1>> t; std::printf("ok\n"); }

pxx: "ambiguous for a call to `tuple`". The tied candidates are the
2-element tuple's `template<bool _Dummy = true, _ImplicitDefaultCtor<_Dummy,
_T1, _T2> = true> tuple ()` and its `_ExplicitDefaultCtor` twin
(/usr/include/c++/15/tuple:2087-2099): both constraints passed.

Fails also for B<n> with `constexpr unsigned long n = Last + 1`, B<1 +
Last>, B<Last * 1>, B<(unsigned long) Last + 1>. Passes for B<Last>,
B<2 + 1>, B<3>. So a value argument that is a non-literal constant
expression. Evaluated from user code, _TupleConstraints<true, int,
B<...>>::__is_implicitly_default_constructible () and
__is_explicitly_default_constructible () give 1 and 0 as g++ does, and
is_same<B<Last + 1>, B<3>> is 1, so the difference arises inside the
instantiated tuple's constraint (the NTTP default with _Dummy).

Seen as llvm InstrProf.cpp's unique_ptr<std::array<std::vector<...>,
IPVK_Last - IPVK_First + 1>> (unique_ptr.h:169, `_M_t ()`), after its
first error (the scoped-enum fix) was gone.

Found by claude-cxx, 2026-12-25.

## Fixed 2026-12-25

A value argument over namespace-scope enumerators and constants is
closed (CxtClosedNode, cxx_template.inc): it was dependent under every
context, so the constructor constraints went unchecked. Test
a_value_argument_over_namespace_constants_is_not_dependent.
