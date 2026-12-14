# bug: `__builtin_nextafterf` is an undeclared function

llvm lib/Support/BalancedPartitioning.cpp: std::nextafter (float, float) is
`__builtin_nextafterf`, and crtl had only the double nextafter. Unlike
lroundf, it cannot call the double form: the next float after x is not the
next double. crtl gains nextafterf (the same bit walk over 32 bits), declared
in math.h and in the C stage's builtin table (CCrtlMathName). The unit
compiles.

Test: test/c_builtin_nextafterf_steps_one_float.c (rc 51, as gcc and libm).
