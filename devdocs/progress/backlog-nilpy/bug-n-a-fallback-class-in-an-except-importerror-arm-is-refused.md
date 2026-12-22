---
track: N
prio: 45
type: bug
status: backlog
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, classes, import]
blocked-by: []
summary: "`try: from m import X` / `except ImportError: class X: ...` is refused with `expected expression` on the class keyword. Loud. The other shapes of a class under a module-level if or try work since 2026-12-22."
---

# A fallback class in an except ImportError arm is refused

```python
try:
    from fastthing import Table
except ImportError:
    class Table:
        def r(self):
            return "slow"
print(Table().r())
```

PyClassRebind (pylexer.inc) declines a class whose name anything but a class
statement also binds. Whether the import resolves is known at compile time, but
only after the lexer: hoisting the class under its own name would let it win
over an import that DID resolve, silently. Either the decision moves to where
the guard is evaluated, or the class gets a hidden name and the arm keeps
`Table = <hidden>` with the import binding the same variable.
