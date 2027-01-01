---
summary: "Str(1.5e22:0:2, s) and writeln to a Text file gave 1.5e+22, and 13690094999999998:0:2 gave 13690094999999997.44"
type: bug
prio: 60
track: P
status: done
---
# Str of a large real with decimals

Str, a write to a Text file and a console write with a variable number of decimals share
`StrFloat`. From 9.2e18 on it gave an exponent form, where the console and fpc write the digits.
Between 2^52 and 9.2e18 after scaling it multiplied by 10^decimals in a Double, which is rounded,
so digits came out wrong, before the point too. Both take exact paths now. Against exact decimals
of 4000 random values: 231 inexact before, 9 now (last-digit ties), fpc 223.

Found by small programs compared with fpc, 2027-01-01. Test:
`test_str_of_large_reals_with_decimals`.
