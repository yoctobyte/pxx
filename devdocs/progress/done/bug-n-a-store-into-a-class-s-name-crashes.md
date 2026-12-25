---
slug: bug-n-a-store-into-a-class-s-name-crashes
title: "C.__name__ = 'x' crashes at run time"
track: N
type: bug
prio: 25
status: done
owner: ""
created: 2026-12-25
found-by: pxx-nilpy
tags: [nilpy]
blocked-by: []
summary: "Assigning a class's __name__ compiles and then stops with SIGSEGV; CPython renames the class."
---

```python
class C:
    x = 1
C.__name__ = "Dd"
print(C.__name__, C)      # CPython: Dd <class '__main__.C'>
```

The store is lowered through the read's node, which is a string literal's
address. Old: present before batch 62. The read `C.__name__` is folded from
the class's declared name, so a fix has to move both to the run-time record,
or refuse the store at compile time.

## Fixed

commit PENDING-COMMIT. A store renames the class in a table (`pycls_rename`, pylib) that
every reader of a class name asks; in a module that stores to some
`X.__name__`, `C.__name__` is read at run time (`PySubClassNames`, pysub.inc).
The repr keeps the qualified name, as in CPython.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
