---
summary: "C on x86-64: expl, logl, powl, sinl, fmaxl, rintl, hypotl and the other long double functions of crtl were macros through double: expl (10000.5L) was inf, logl (0x1p12000L) inf, sinl of a tiny value 0, fmaxl lost the last bits"
type: bug
prio: 70
track: C
status: done
---
# Long double functions computed as doubles

A long double has 80 bits on x86-64 since 2026-12-23, but crtl had only the exact operations at that width; the rest
were `#define expl(x) ((long double)exp(x))`. Silent, also in v458; not under --system-libs and not in C++, which use
libm's. Now functions (x87, exact integer steps for fmal, remquol, powl's whole powers and the reduction of large
angles). Against glibc on 286,765 results: 4 ulps at most; erfl, erfcl, tgammal, lgammal keep a double's precision over
a long double's range. Off x86-64 they are functions too, with a double's value. New: nextafterl, nexttowardl there.
Also: `__builtin_expl` and kin in C. Found through the red crtl declaration census (`&fmaxl` was undeclared).
Tests: `c_long_double_functions`, `c_long_double_functions_range`.
