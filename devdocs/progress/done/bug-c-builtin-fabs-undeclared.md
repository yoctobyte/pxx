# bug: `__builtin_fabs` was "call to undeclared function"

libstdc++'s std::abs (double) (bits/std_abs.h) is `__builtin_fabs (x)`;
llvm's FileUtilities.cpp reaches it without including <math.h>, and the C
stage knew no such builtin. __builtin_fabs / __builtin_fabsf now map to
crtl's fabs / fabsf (the explicit library-builtin list in cparser.inc) and
__builtin_fabsl to fabs (crtl math.h defines fabsl as fabs); their
prototypes are added for a unit that mentions them (CAddLibBuiltinDecls),
like memcpy's.

Test: test/c_builtin_fabs_is_the_library_fabs.c (rc 42).
