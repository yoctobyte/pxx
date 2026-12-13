# bug: __builtin_ceil / __builtin_floor were undeclared

libstdc++'s <cmath> std::ceil and std::floor call `__builtin_ceil(f, l)` and
`__builtin_floor(f, l)`. cmake cmQtAutoGenerator.cxx failed at the C stage:
"call to undeclared function: __builtin_ceil". The same gap as
__builtin_fabs (bug-c-builtin-fabs-undeclared): the builtins now map to
crtl's ceil, ceilf, floor and floorf (ceill and floorl are crtl macros for
the double forms), and CAddLibBuiltinDecls declares them when the source
names the builtin.

Test: test/c_builtin_ceil_floor_are_the_library_functions.c (rc 45, as gcc).
