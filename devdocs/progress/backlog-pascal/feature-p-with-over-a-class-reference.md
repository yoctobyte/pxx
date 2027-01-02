---
summary: "Pascal: `with c do V := 1` over a `class of T` variable is refused (`with needs a record, class or interface`); fpc takes it"
type: feature
prio: 15
track: P
status: open
---
# `with` over a class reference

`c.V`, `c.P` and `c.Make` work through a class reference; `with c do` is refused. Loud.
