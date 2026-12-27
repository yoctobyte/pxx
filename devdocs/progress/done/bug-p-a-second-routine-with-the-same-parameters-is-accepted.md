---
summary: "two routines with one name and the same parameters were accepted, the second body ignored"
type: bug
prio: 40
track: P
---

# two routines with one name and the same parameters were accepted, the second body ignored

**Status: fixed 2026-12-27 (dupwt).** An error now. Overloads over types that are one here (string and UnicodeString,
Double and Extended) stay allowed. The compiler itself had one such pair, Rv32CodeWord.
