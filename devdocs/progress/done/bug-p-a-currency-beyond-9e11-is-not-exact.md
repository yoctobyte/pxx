---
summary: "Currency was a Double, so an amount beyond 9E11 lost its last decimals without a word; it is an Int64 of ten-thousandths now, as in fpc, exact to 9.2E14"
type: bug
prio: 70
track: P
status: done
owner: dupwt
---
# A Currency beyond 9E11 is not exact

`c := 123456789012345.6789; writeln(c:0:4)` lost decimals, and so did sums and StrToCurr of such
amounts. Currency is a kind of its own now (tyCurrency): eight bytes, an Int64 of ten-thousandths.
`PInt64(@c)^`, files and packed records are laid out as fpc's, and a routine for Currency and one
for Double are two overloads.

How it works: an operator with a Currency operand has type Currency and stays a tree until it is
stored, passed or written. Exact sums are Int64 arithmetic; the rest goes through a pair of
Doubles (TPXXCurX in builtin.pas), rounded once, a half to the even digit. To the back ends it is
an Int64 (KindIsWord, KindIsInt64Like). IRCurStoreCheck stops the compiler when a real or a small
integer is about to be stored as a Currency without having been converted, or the other way round.
To Python a Currency of a Pascal unit is a float.

Differences from fpc that stay:
- a Variant holds a Currency as a Double (VarType varDouble); an amount a Double cannot hold
  raises EIntOverflow instead of being rounded;
- `Abs(c)` is a Currency, in fpc a Double;
- FormatCurr gives every digit of a large amount, fpc's loses some;
- a constant expression beside a Currency (`c * (33 + 7.77777)`) counts as one literal, as in fpc;
- `q + 100.5` with q an integer is a Double, in fpc a Single.

Found by small programs compared with fpc, 2027-01-01. Tests: `test_currency_*` and
`test_nilpy_currency_of_a_pascal_unit`.
