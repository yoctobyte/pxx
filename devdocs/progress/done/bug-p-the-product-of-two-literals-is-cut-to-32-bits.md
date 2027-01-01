---
summary: "n := 86400000 * 200 stored 100130816: the product of two literals was cut to 32 bits when those read as a positive number"
type: bug
prio: 95
track: P
status: done
---
# The product of two literals is cut to 32 bits

`n := 86400000 * 200` (n: Int64) gave 100130816 for 17280000000, silently, on every target and
at every level. The compile-time fold kept the product in an Integer and tested that for
0..2^31-1, so half of all products above 2^32 passed the test with their low 32 bits;
`100000 * 200000` was right because its low half is negative. Constants declared with `const`
and C were never affected.

Since 7a168b5962 (2026-11-20), in v458. Found by random expressions compared with fpc,
2027-01-01. Test: `test_products_of_two_literals`.

Found with it: `q > 3 + 4` and `q > Int64(7)` with q a QWord above 2^63 were False; a constant
expression is typed by its value, as a literal is.
