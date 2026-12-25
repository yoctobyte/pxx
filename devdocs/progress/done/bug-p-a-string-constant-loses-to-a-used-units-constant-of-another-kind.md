---
summary: "const PathSeparator = 'mine' in a program that uses SysUtils read SysUtils' ':' instead, silently"
type: bug
prio: 60
track: P
---

# A string constant lost to a used unit's constant of another kind

**Status: fixed 2026-12-25 (dupwt).** String constants, set constants and other
constants live in three tables. When a string or set constant and a symbol of
the same name were both global, the symbol won, whichever unit it came from. So
a program's own string constant was hidden by an integer, char or real constant
of a used unit, and the unit's value was printed without a word.

SymHidesConst now decides: the inner scope, then the unit being compiled, then
the unit named later. Constant declarations ask the same (NearStrConst).
