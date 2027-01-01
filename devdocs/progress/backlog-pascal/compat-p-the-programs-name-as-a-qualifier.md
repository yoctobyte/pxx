---
summary: `progname.TInfo` and `progname.Counter` are refused; fpc takes the program's own name as a qualifier
type: compat
prio: 20
track: P
status: open
---
`program g1; type TInfo = ...; var x: g1.TInfo;` is "unknown type" here, as is
`g1.Counter` for a global of the program. Units work
(bug of 1 Jan: unit-qualified types); the program's own name is not in the unit
table. Loud, not silent.
