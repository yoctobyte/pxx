---
track: N
prio: 22
type: feature
status: done
owner: ""
---

# `mod.Cls.attr, z = 1, 2` is refused

`Cls.attr, z = ..` works (batch 18, PyClsVarTarget); with the module in front,
`mod.Cls.attr` as one of several targets is a compile error. Loud. Spell it with
`from mod import Cls`, or as two statements.

## Fixed

PySubModTargets (pysub.inc) sends it through a name of its own.
Commit PENDING-COMMIT. Test: test_nilpy_module_class_attr_target.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
