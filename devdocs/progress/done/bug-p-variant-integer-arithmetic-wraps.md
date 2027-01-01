---
summary: "v + 1 with v a Variant holding High(Int64), or a product above 2^63, wrapped to a negative number; fpc goes over to a Double"
type: bug
prio: 65
track: P
status: done
---
# Variant integer arithmetic wraps

`a := High(Int64); a + 1` gave -9223372036854775808 and 25! computed in a Variant a meaningless
number, silently, on every target. In fpc `+`, `-` and `*` of two integers that do not fit 64
bits give a Double. x86-64 jumps to its floating-point path on overflow, the other targets test
in `PXXVarBinOpPas`. QWord values above 2^63 are treated as before (fpc wraps there too).

With it: `WeeksInYear` of the first days of January gave the weeks of the year before.

Found by random calls compared with fpc, 2027-01-01. Test: `test_variant_integers_that_overflow`.
