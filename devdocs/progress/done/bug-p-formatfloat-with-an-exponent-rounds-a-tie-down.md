---
summary: "FormatFloat('0.###E+00', 12345) gave 1.234E+04, fpc 1.235E+04: a tie went to the even digit"
type: bug
prio: 30
track: P
status: done
---
# FormatFloat with an exponent rounds a tie down

The other pictures round an exact half up, and so does this one now. Found by comparing with fpc,
2027-01-01. Test: `test_formatfloat_exponent_ties`.
