---
track: N
prio: 30
type: bug
blocked-by: []
status: backlog
owner: ""
summary: "`\"%x\" % (1 << 500)` raises ValueError: format spec \"x\" on an arbitrary-precision int is not supported. bin() of the same value works."
---

# `%x` of an arbitrary-precision int is refused

Found 2026-12-23. Loud, at run time. `bin(1 << 5000)` works, so the digits are
reachable; also check `%o`, `%X`, `format(n, "x")` / `"b"` / `"o"` / `"#x"`,
and f"{n:x}". bin() of a big int also looked quadratic (10000 bits: 1.5 ms).
