---
track: N
prio: 25
type: feature
status: backlog
owner: ""
---

# `int(x)` of a typed float beyond 2^63 raises instead of giving a big int

`x = 1e30; print(int(x))` prints 1000000000000000019884624838656 in CPython.
pxx types int(<float>) as Int64 and raises OverflowError (it saturated silently
until 2026-12-23). Through a variant (`int(xs[0])`) it is exact. The same holds
for round(x) and math.floor/ceil/trunc. Typing them all as promotable would slow
every int(x); a literal or a constant-folded argument could be decided at
compile time.
