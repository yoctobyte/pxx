---
summary: "Currency is a Double here, so an amount beyond 9E11 loses its last decimals without a word; fpc counts ten-thousandths in an Int64, exact to 9.2E14. To be fixed or refused before the final pin"
type: bug
prio: 70
track: P
status: open
owner: dupwt
---
# A Currency beyond 9E11 is not exact

`c := 123456789012345.6789; writeln(c:0:4)` loses decimals, and so do sums and StrToCurr of such
amounts. Up to 9E11 values, sums, differences and products are exact
(bug-p-sums-and-products-of-currency-are-not-exact). Other traces of the Double: `PInt64(@c)^`
is not the scaled number, a file or packed record with a Currency written by fpc is misread, and
overloads for Currency and Double are one routine.

Wanted: storage as Int64 scaled by 10000 with SEM_CURRENCY telling it from an Int64. Places that
know the identity today: PasCurRound, PasCurDecimals, NodeSemIdOf, CurRoundBits (constants),
the write paths, `array of const` (vtCurrency), Variants, RTTI (ftCurr) and the sysutils routines
CurrToStr, CurrToStrF, FormatCurr, StrToCurr. Final-pin rule: a fix or a loud compile error.
