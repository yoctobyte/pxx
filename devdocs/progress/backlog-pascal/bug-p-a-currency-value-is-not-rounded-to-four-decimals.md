---
summary: "a Double passed or assigned to a Currency keeps all its digits; fpc rounds to four decimals, so c1 = c2 differs"
type: bug
prio: 30
track: P
---

Currency is Double here. AssertEquals(msg, 5.79, x) of fpcunit takes its Currency
overload in both compilers; 5.79 and 1.23 + 4.56 are equal in fpc and one bit
apart here. Eleven tests of fpexprpars fail for that alone. Rounding where a real
becomes a Currency (assignment, argument, result) would do; the type needs an
identity of its own for it, which is what is missing.
