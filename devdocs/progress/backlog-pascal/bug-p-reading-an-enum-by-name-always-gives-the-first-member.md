---
summary: "Val, Read(f, e), ReadLn(e) and ReadStr into an enum variable parse a number, so 'green' gives the first member"
type: bug
prio: 55
track: P
---

# Reading an enum by name always gives the first member

fpc reads the member name, without regard to case. Here the text goes through
the integer Val, which fails and leaves 0. `Val('green', e, code)` also returns
code 1. Writing an enum already uses the names (StrEnum, strfmt.pas); reading
needs the same table and the opposite lookup.
