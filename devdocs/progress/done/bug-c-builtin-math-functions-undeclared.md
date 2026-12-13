# bug: gcc's math __builtin_<f> were undeclared beyond fabs/ceil/floor

libstdc++'s <cmath> calls __builtin_log10, __builtin_sqrt, __builtin_pow
and so on. llvm Signals.cpp stopped at "call to undeclared function:
__builtin_log10". After fabs and ceil/floor were added one at a time, this
covers the rest: CCrtlMathName/CCrtlMathProto (cparser.inc) is generated from
lib/crtl/include/math.h's extern prototypes, and CCrtlMathL lists the long
double forms math.h defines as macros for the double one. ParseCPrimary maps
__builtin_<f> to f (or to the double form), and CAddLibBuiltinDecls
declares what the source names. nan is left out, since its builtin takes a
string.

Regenerate the table when math.h gains a function.

Test: test/c_builtin_math_functions_are_crtls.c (rc 74, as gcc).
