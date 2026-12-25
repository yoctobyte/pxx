---
summary: "uses Generics.Collections cost 24 s of compile time, now 3.7"
type: perf
prio: 80
track: P
---

# uses Generics.Collections cost 24 s of compile time, now 3.7

**Status: fixed 2026-12-25 (dupwt).** Each template sweeps the whole token stream for every template known, to a
fixed point, and built a string for each identifier it passed. The sweeps
jump along an index of the `<` tokens (NextLtAt), kept by TokSpliceGen, and
compare without a string. SysUtils plus Classes is 2.3 s.
