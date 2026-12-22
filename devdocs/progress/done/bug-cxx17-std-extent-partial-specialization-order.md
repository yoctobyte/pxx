# bug: std::extent<int[7]>::value -- the two array partial specializations are not ordered

libstdc++'s `std::extent` has two partial specializations that both
match `extent<int[7], 0>`:

    template<typename _Tp, size_t _Size>
      struct extent<_Tp[_Size], 0> : public integral_constant<size_t, _Size> { };
    template<typename _Tp, unsigned _Uint, size_t _Size>
      struct extent<_Tp[_Size], _Uint> : public extent<_Tp, _Uint - 1>::type { };

The first is more specialized (its `0` against `_Uint`), so the value
is 7. pxx reports "a dependent name outside a template instantiation (at
`value`)" for `std::extent<int[7]>::value`, even outside any template.
The same shape without the standard library:

    template <typename T, T v> struct ic { static constexpr T value = v; using type = ic; };
    template <typename T, unsigned U = 0> struct ext : ic<unsigned long, 0> {};
    template <typename T, unsigned long S> struct ext<T[S], 0> : ic<unsigned long, S> {};
    template <typename T, unsigned U, unsigned long S> struct ext<T[S], U> : ext<T, U - 1>::type {};
    // ext<int[7]>::value, ext<int[2][5], 1>::value, ext<int>::value

g++ prints `7 5 0`. pxx (6617f125de plus the mptr batch) says "`value`
was not declared". Look at partial ordering in CxtChooseSpec when one
specialization has a literal value argument where the other has a
parameter, and at the base `ext<T, U - 1>::type` with U = 0 if the wrong
one is chosen.

Found 2026-12-14 while reducing cmake's cm::contains on a C array (not
the cause there).

## Done (2026-12-22)

Fixed by CxtSynthVal (a synthesized value parameter is a large positive
value, so it reads as an array bound in partial ordering). Checked on
master 68409c26c0: the ext toy and std::extent<int[7]>,
std::extent<int[4][5], 1> print "7 5 0 7 5", as g++.
