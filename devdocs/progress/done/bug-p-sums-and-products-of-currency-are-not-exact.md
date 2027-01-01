---
summary: "With Currency values 0.1 + 0.2 = 0.3 was False and Trunc(c * 100) of 4.35 gave 434; CurrToStr cut amounts at 15 digits"
type: bug
prio: 70
track: P
status: done
---
# Sums and products of Currency are not exact

fpc counts a Currency in ten-thousandths; here it is a Double, rounded to four decimals when it is
stored. Inside an expression the sum of two was not rounded, so comparisons, Trunc and Frac saw
the error of the Double. The lowering now works out how many decimals an expression can have (4
for a Currency, 8 for the product of two, none for an integer) and rounds sums, differences and
products to them, which gives one Double per value. After a division or with a real variable the
digits stay, as in fpc.

With it:
- `CurrToStr` gives all four decimals up to 9E11 (`FloatToStr` stopped at 15 digits); beyond that a
  Double holds fewer and so does the text. fpc is exact up to 9.2E14: that needs a real 64-bit
  Currency, which pxx does not have.
- `-0.0005` as `%m` is `0.00$`, not `-0.00$`.

Found by small programs compared with fpc, 2027-01-01. Tests: `test_currency_sums_and_products`,
`test_currency_in_expressions`.
