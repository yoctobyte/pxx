---
summary: "At -O3 a character array field or row given to an inlined PChar parameter arrived as its first character"
type: bug
prio: 70
track: A
---

# At -O3 a character array field or row given to an inlined PChar parameter arrived as its first character

**Status: done 2026-12-28 (dupwt).** Such an argument is typed Char; the inliner lowered it raw instead of through the conversion of an ordinary call. `StrEnd(r.b)` crashed. Found by running every Pascal test at -O3.
