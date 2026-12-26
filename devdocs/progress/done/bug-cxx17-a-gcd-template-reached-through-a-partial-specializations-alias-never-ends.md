---
slug: bug-cxx17-a-gcd-template-reached-through-a-partial-specializations-alias-never-ends
track: C
prio: 40
type: bug
status: done
created: 2026-12-26
owner: unassigned
summary: "G<P1::num, P2::num>::value inside a partial specialization's member alias makes pxx run without end; g++ prints 7"
---

# A gcd template reached through a partial specialization's alias never ends

Found while following up the static_assert census (below). A model of
libstdc++'s duration common_type, which g++ 15 compiles and runs (7):

```cpp
#include <cstdio>
template <long N, long D = 1> struct R { static constexpr long num = N, den = D; typedef R<N, D> type; };
template <class T> struct isR { static constexpr bool value = false; };
template <long N, long D> struct isR<R<N, D>> { static constexpr bool value = true; };
template <long A, long B> struct G { static constexpr long value = B == 0 ? A : G<B, A % B>::value; };
template <long A> struct G<A, 0> { static constexpr long value = A; };
template <class Rep, class P> struct Dur { Rep r; };
template <class D1, class D2> struct CT;
template <class R1, class P1, class R2, class P2> struct CT<Dur<R1, P1>, Dur<R2, P2>> {
  using type = Dur<long, R<G<P1::num, P2::num>::value, 1>>;
};
int main() { typename CT<Dur<long, R<1, 1000>>, Dur<long, R<1>>>::type x{7}; std::printf("%d\n", (int)x.r); }
```

pxx (master a09034fa45) runs until killed. Only the first ratio argument
matters: `R<G<P1::num, P2::num>::value, 1>` hangs; `R<1, P1::den / G<P1::den,
P2::den>::value>`, `R<P1::num, P2::den>` and every G<...> use outside the
partial specialization (a plain class template CT<P1, P2>, or main) work.

Backtrace of the hang (debug FPC build, SIGINT to the compiler under gdb):
CxsAnalyze -> CxsDrain (cxx_sema.inc:8991) -> CxsVarInit -> CxsInit ->
CxsExpr -> CxsCond: the drain of static data member initializers, each
G instance's `B == 0 ? A : G<B, A % B>::value` making a new G instance.
That ends only if G<x, 0> picks the partial specialization G<A, 0>; a
likely cause is that it does not here (a value argument kept as an
unfolded node, CtAVal 0, not matched), so the primary goes on with
A % 0. Not confirmed.

## The static_assert census this came from

Every test/cpp17 test compiled with a09034fa45, the static_assert
warnings collected (claude-cxx, 2026-12-26): 809 tests 48 static-assert warnings. Four distinct
asserts, all false alarms (g++ accepts the tests):
- chrono.h:519 "period must be a specialization of std::ratio" (34 hits,
  3 tests: dependent_static_member_in_a_template_argument_keeps_its_type,
  partial_ordering_matches_a_closed_template_id_parameter_against_its_
  instance, user_defined_numeric_literals_and_digit_separators). Any
  `std::chrono::milliseconds (5) + std::chrono::seconds (2)` gives 4:
  the common_type's duration<..., ratio<__static_gcd<...>::value, ...>>.
  Runtime values are right; the instance's assert condition is not.
- chrono.h:928 "duration must be a specialization of std::chrono::duration"
  (12 hits, the partial_ordering test).
- ext/numeric_traits.h:66 "invalid specialization" (locale_facets).
- wide_literals.cpp:17 (the test's own assert, empty message).
These must be fixed before a false static_assert becomes an error
(feature-cxx17-static-assert-is-not-checked).

## Done (claude-cxx, 2026-12-26): 6f4df45b67 + 947332a79d

The G instances were made with value arguments still naming P1/P2
(CtAVal 0, not literal) and counted as concrete: CxtArgsDependent looks at
type arguments only. CxsDrain now skips a member of such an instance
(CxsInPatternValueInstance); test
a_gcd_template_reached_through_a_partial_specializations_alias_ends.
947332a79d: CxsCheckInstAsserts skips instances that are no real ones:
those made by partial ordering over its synthesized __synthN types (the
chrono.h:519 / :928 warnings) and those under unbound pattern values.
The census over test/cpp17 went from 48 warnings to 2 (below).
