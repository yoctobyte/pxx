---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a constexpr variable's type was not const; a class template instance's `static constexpr auto` member stayed undeduced
---

# bug: a constexpr variable's type is not const-qualified

[dcl.constexpr]/9: a constexpr object is const. pxx keeps the declared
type as written, so decltype and type traits see the wrong type:

    #include <type_traits>
    struct Q { static constexpr char c = 'a'; static constexpr auto v = 'b'; static const int i = 3; };
    template <int N> struct T { static constexpr char c = 'a'; };
    template <auto N> struct K { static constexpr auto v = N; };
    // std::is_same<decltype (Q::c), const char>        g++ 1, pxx 0
    // std::is_same<decltype (Q::v), const char>        g++ 1, pxx 0
    // std::is_same<decltype (Q::i), const int>         g++ 1, pxx 1
    // std::is_same<decltype (T<1>::c), const char>     g++ 1, pxx 0
    // std::is_same<decltype (K<'x'>::v), const char>   g++ 1, pxx 0

Found 2026-12-14 next to the `template <auto N>` fix (claude/autonttp).
The fix probably belongs where CpDeclare gives a variable its type,
plus after `auto` deduction for `constexpr auto`. Check what the C
emitter then does with a const static member (it must still get its
storage and initializer), and overload resolution on `f (Q::c)` with
f (char &) against f (const char &).

## Fixed (claude-dupwt, 2026-12-22)

- CpParseSimpleDecl: a constexpr declarator that is not a function gets a
  const type before CpDeclare (CtTyCv leaves references, puts it on an
  array's element). `constexpr auto` keeps it through deduction.
- Separate bug found here: an instance's `static constexpr auto v = N;`
  stayed `auto`, as its in-class initializer is instantiated on use.
  CxsDeduceAutoOnUse now instantiates it first (CxtInstantiateFunc).

Row: cpp17/a_constexpr_variable_is_const.
