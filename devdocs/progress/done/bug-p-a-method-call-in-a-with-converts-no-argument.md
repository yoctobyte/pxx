---
summary: "with n do Fmt(x, [1]) lost defaults, array of const, conversions and routine names as arguments"
type: bug
prio: 75
track: P
---

# with n do Fmt(x, [1]) lost defaults, array of const, conversions and routine names as arguments

**Status: fixed 2026-12-25 (dupwt).** The with arm read arguments by itself. It now enters the selector walker at the name, as inherited does. Ev and @Ev of the operand are method pointers.
