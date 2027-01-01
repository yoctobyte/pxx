---
summary: "Regression of c83e7b1391 and 4e342ebc3b: +v of a True was -1 in Nil Python and sumprod([True, 2], [3, 4]) 5; in Pascal -v of a Variant Low(Int64) was a Double and of True 1"
type: bug
prio: 90
track: A
status: done
---
# True counts as -1 in Python

Pascal's rule that True in a Variant is -1 was put into PXXVarNumCoerce. pylib is Pascal source,
so its Variant arithmetic followed it. pylib now sets PXXVarTrueIsOne at its start, and True is 1
in a Nil Python program.

`-v` was lowered as `v * -1`, which overflows for Low(Int64) and gives 1 for True. It calls
PXXVarNeg now: itself and -1, as in fpc.

Found by pxx-nilpy's full check, 2027-01-01: nine existing tests. `test_minus_of_a_variant` adds
the Pascal rows.
