---
summary: "Inc(GetC.F), Include(GetC.S, 1), SetLength(GetC.S, 1) were an undefined variable"
type: bug
prio: 50
track: P
---

# Inc(GetC.F), Include(GetC.S, 1), SetLength(GetC.S, 1) were an undefined variable

**Status: fixed 2026-12-25 (dupwt).** PlaceStartsWithCall sends them to the expression parser.
