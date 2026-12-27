---
summary: "`const M: M[0] was 0, @M[2] was refused"
type: bug
prio: 35
track: P
---

# `const M: M[0] was 0, @M[2] was refused

**Status: fixed 2026-12-27 (dupwt).** Element 0 is the length, as in fpc. Also Length(WideChar) is 1, SimpleRoundTo has its default digits, and --mimic-fpc defines FPC_LITTLE_ENDIAN and the FPC_HAS_ names that hold.
