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
