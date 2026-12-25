---
summary: "System.WriteLn(x) was an undefined variable"
type: bug
prio: 45
track: P
---

# System.WriteLn was refused

**Status: fixed 2026-12-25 (dupwt).** Write, WriteLn, Read and ReadLn are keywords to the lexer, which the strip of
a `System.` qualifier did not take.
