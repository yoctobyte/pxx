---
summary: "Variant arithmetic: True counted as 1 instead of -1 (True and 2 gave 0), 7.9 div 2 cut to 3 where fpc rounds to 4, and 1 + '$10' gave 17 where fpc raises"
type: bug
prio: 60
track: P
status: done
---
# Variant arithmetic with Booleans, fractions and hexadecimal text

Against fpc 3.2.2, silently, on every target:

- a Boolean in a Variant counts as -1 (as `i := v` already did): `v + 2` is 1, `v and 2` is 2
  with v True; here 3 and 0. `and`, `or`, `xor` of two Booleans stay a Boolean.
- `div`, `mod`, `and`, `or`, `xor`, `shl`, `shr` round a fraction: `7.9 div 2` is 4, here 3. Text
  has to be an integer there: `'1.5' div 2` raises.
- `+ - * /` take decimal text only: `1 + '$10'` raises, here 17.

Left: `'12' + 2` is a Double in fpc and an Int64 here (both print 14); a comparison of a Boolean
with text raises or compares as numbers here.

x86-64 has its own code for this (EmitVarBinOp); both now use `PXXVarNumCoerce` and the new
`PXXVarIntCoerce`. Found by random calls compared with fpc, 2027-01-01. Test:
`test_variant_arithmetic_with_booleans_and_fractions`.
