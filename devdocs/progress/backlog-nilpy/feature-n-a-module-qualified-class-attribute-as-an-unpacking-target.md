---
track: N
prio: 22
type: feature
status: backlog
owner: ""
---

# `mod.Cls.attr, z = 1, 2` is refused

`Cls.attr, z = ..` works (batch 18, PyClsVarTarget); with the module in front,
`mod.Cls.attr` as one of several targets is a compile error. Loud. Spell it with
`from mod import Cls`, or as two statements.
