# bug: `__builtin_lroundf` is an undeclared function

cmake CTest/cmCTestTestHandler.cxx: libstdc++'s std::lround (float) is
`__builtin_lroundf`, and the C stage stopped with "call to undeclared
function: __builtin_lroundf". crtl's math.h has lrint, llrint, lround and
llround, but the generated builtin table (CCrtlMathName) had left them
out, and crtl has no float or long double forms.

The four are now in the table. Their long double forms (CCrtlMathL) and
float forms (the new CCrtlMathF) call the double function: a float widens
to double exactly, so the result is the same. The unit compiles.

Test: test/c_builtin_lround_family_is_the_library_rounding.c (rc 57, as gcc).
