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
