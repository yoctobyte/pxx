---
summary: "-O3: function F(n: Integer): Integer; begin Result := Bump(n) + n; end; gave the old n for F(1)"
type: bug
prio: 90
track: P
---

# -O3: function F(n: Integer): Integer; begin Result := Bump(n) + n; end; gave the old n for F(1)

**Status: fixed 2026-12-27 (dupwt).** A constant argument stands for the parameter at each use. A body that passes a
parameter by reference is not inlined any more.
