---
summary: "o.F(point) and o.F(rect) both ran the first F declared"
type: bug
prio: 80
track: P
---

# Method overloads that differ in a record type ran the first body

**Status: fixed 2026-12-25 (dupwt).** Free routines compared the record types, methods did not, so the first method
declared was called with the other record's bytes. They are compared now, and
a conversion operator is the last choice. A static F(R1, R2) and an instance
F(R) of a record also shared one body: Self made their parameters look alike
(bug-p-a-static-and-an-instance-overload-share-a-body).
