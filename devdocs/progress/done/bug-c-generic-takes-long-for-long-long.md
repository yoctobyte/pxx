---
summary: "C: `_Generic((long long)x, ...)` took the `long` association"
type: bug
prio: 45
track: C
---

# C: `_Generic((long long)x, ...)` took the `long` association

**Status: done 2026-12-29 (dupwt).** So did 5LL + 1, a call through a function pointer, typeof of a call and *pp; int and long met on 32-bit targets. The rank is recorded with the node (ASTCLongRank) for casts and folded operators, and with the signature of a function pointer. A _Generic inside an association of another overwrote its descriptors.
