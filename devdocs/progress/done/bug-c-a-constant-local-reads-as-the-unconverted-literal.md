---
summary: "signed char s = 200; read as 200: a constant local kept the literal without its type"
type: bug
prio: 80
track: C
---

# signed char s = 200 read as 200

**Status: fixed 2026-12-28 (dupwt).** On master from c5a1d771a4 (2026-12-27): CFoldConstLocals replaced the reads of a local that is only ever given one constant by that literal, unconverted. It is converted to the type of the local at the store. Test c_constant_local_keeps_its_type, against gcc.
