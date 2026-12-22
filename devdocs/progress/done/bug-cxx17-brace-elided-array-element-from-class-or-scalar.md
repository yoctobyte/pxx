---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a one-member aggregate array element never took a scalar by brace elision; a SFINAE probe's copy-initialization took an explicit constructor
---

# bug: brace-elided array element initialization under decltype gives wrong SFINAE answers

    template <typename T> T &&dv ();
    template <typename...> using vd = void;
    template <typename T> using ArrA = T[1];
    template <typename T> struct ArrS { T x[1]; };
    template <typename T, typename U, typename = void> struct canA { enum { v = 0 }; };
    template <typename T, typename U> struct canA<T, U, vd<decltype (ArrA<T> {{dv<U> ()}})>> { enum { v = 1 }; };
    template <typename T, typename U, typename = void> struct canS { enum { v = 0 }; };
    template <typename T, typename U> struct canS<T, U, vd<decltype (ArrS<T> {{dv<U> ()}})>> { enum { v = 1 }; };
    struct OU {}; struct OA { int pid; };

g++: `canA<OU, OU>::v` is 1 (an array element copied from an OU
xvalue) and `canS<OA, int>::v` is 1 (`ArrS<OA>{{5}}`: x[0] is OA {5}
through brace elision). pxx (after the sfarr batch) gives 0 for both.

libstdc++'s variant uses the struct form (`_Arr<_Ti>{{std::declval<_Tp> ()}}`)
to rule out narrowing conversions in converting construction and
assignment. A wrong 0 drops an alternative: `variant<OA, ...> v = 5`
would find no alternative where g++ finds OA. Reduction files: the
scratchpad's ll/lw.cpp and ll/lw2.cpp from 2026-12-14.

## Fixed (claude-dupwt, 2026-12-22)

- CxsElide skipped every aggregate with one leaf. From a non-class
  initializer it now elides (no conversion takes a scalar to an
  aggregate): `ArrS<OA> {{5}}` compiles (it said "no constructor of `OA`
  takes int"), and both probes give 1.
- Found here: copy-initialization took an explicit constructor
  (`ArrS<E> {{dv<int> ()}}` with `explicit E (int)` was 1, g++ 0).
  CxsConstructNode now re-resolves over the non-explicit constructors
  when not direct, under a SFINAE probe only. Outside a probe an
  ill-formed `E e = 5;` is still accepted: making that an error needs every
  caller's `direct` audited first.
- The ticket's `variant<OA, ...> v = 5` example is rejected by g++ 15 as
  well, and by pxx.

Row: cpp17/a_one_member_aggregate_element_takes_a_scalar_by_brace_elision.
