---
slug: bug-n-a-dict-or-list-annotation-ignores-a-subclass-override
title: "In an imported module, def f(d: dict): d.keys() runs dict's keys on the importer's subclass"
track: N
type: bug
prio: 20
status: done
owner:
created: 2026-12-23
found-by: pxx nilpy
tags: [nilpy, dispatch]
blocked-by:
summary: A module is compiled before its importer, so PyBuiltinMethOverridden cannot see that the importer overrides a dict or list method; an annotated receiver calls the builtin's. Untyped receivers and the main program are right.
---

```python
# xmod.py
def kt(d: dict): return list(d.keys())
# main
class MD(dict):
    def keys(self): return ["k"]
print(kt(MD()))      # CPython ['k'], here []
```

An untyped receiver in a module tests for the exact container and sends the
rest to the run-time dispatcher (compiler/pyparser.inc PyHoldsBuiltinNode).
Doing it for annotated ones costs a test on every dict and list call of a
module; or decide it once for the program, with a pre-scan of the main file
for classes that extend a container.

## Fixed

commit PENDING-COMMIT. The importer is lexed before its modules are parsed, so
`PyOverridesAhead` (pyparser.inc) reads the overrides from its tokens; a module of
a program without one keeps the direct calls.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
