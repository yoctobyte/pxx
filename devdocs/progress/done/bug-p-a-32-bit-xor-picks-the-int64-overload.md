---
summary: "Swap(c xor $FFFFFFFF) took the Int64 overload"
type: bug
prio: 65
track: P
---

# Swap(c xor $FFFFFFFF) took the Int64 overload

**Status: fixed 2026-12-27 (dupwt).** BitOpArgKind: the kind fpc gives and, or, xor, shl and shr over 32 bits, for overloads only. shr keeps its own.
