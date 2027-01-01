---
summary: "Comp is an Int64 here: write(c:0:2) and Str print 4 where fpc prints 4.00, and write(c) 4 where fpc prints 4.000000000000000000E+0000"
type: compat
prio: 15
track: P
---
# A Comp is written as an integer

`Comp` maps to Int64 (`BuiltinTypeKind`, pasparser_lval.inc), so its values are right, but write,
writeln to a Text file and `Str` treat it as an integer and ignore the decimals. fpc writes a real.
A SEM_COMP identity beside the kind, as Currency has, would do; the three write paths each pick
their routine by kind. fpc refuses decimals on any other integer, so nothing else depends on it.

Found by small programs compared with fpc, 2027-01-01.
