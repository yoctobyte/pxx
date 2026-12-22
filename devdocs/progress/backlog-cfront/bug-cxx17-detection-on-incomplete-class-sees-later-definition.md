# bug: a detection trait on a class still incomplete sees its later definition

    template <class T, class = void> struct has_ma : std::false_type {};
    template <class T> struct has_ma<T, std::void_t<decltype (std::declval<T &> () = std::declval<T &&> ())>> : std::true_type {};
    struct V;
    struct A { static constexpr bool early = has_ma<V>::value; };
    struct V { V &operator= (V &&); /* ... */ };
    // A::early: g++ 0 (V incomplete at A's definition), pxx 1

Not yet diagnosed. Two possibilities, not checked:
- pxx evaluates the initializer of `early` where it is used (in main,
  with V complete), not where it is declared.
- An assignment to an object of incomplete class type is not a
  substitution failure in pxx. Rejecting it in CxsAssign, for a class
  neither defined, instantiated nor open, did not change the result.

Code like this is fragile in any compiler ([temp.point]: a different
answer at two points of instantiation is ill-formed, no diagnostic
required), so it is low priority. Found while fixing llvm JSON.cpp:424
(claude/jnull).

## Diagnosis (claude-dupwt, 2026-12-22)

A namespace-scope `constexpr bool e2 = has_ma<V>::value;` before V's
definition is 1 too, so the cause is the first possibility above,
widened: sema (and so every class template instantiation) runs after the
whole translation unit is parsed, when V is complete. Matching g++ needs
the point of instantiation recorded: a class incomplete at the
declaration's position stays incomplete to the probe. That is
architectural. Left open, low priority (ill-formed NDR).
