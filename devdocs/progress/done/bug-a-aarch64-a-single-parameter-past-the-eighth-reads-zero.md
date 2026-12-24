---
summary: "aarch64: a Single parameter past the eighth argument read 0.00"
type: bug
prio: 60
track: A
---

# aarch64: a Single parameter past the eighth argument read 0.00

**Status: fixed 2026-12-24 (dupwt).** The caller's stack slot holds the value as a Double; the callee stored its low
four bytes. It is now narrowed, as for the first eight parameters.
