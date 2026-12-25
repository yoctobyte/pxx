---
prio: 25
type: bug
track: N
status: done
---

# Reading a deleted or not yet bound module name gives a value, not NameError

```python
x = 5
del x
try: print(x)               # CPython: NameError; here: 5
except NameError as e: print(e)

def g():
    global y
    y = 3
try: print(y)               # CPython: NameError; here: None
except NameError as e: print(e)
g()
print(y)
```

A def that reads such a name behaves the same. `del x` releases nothing it can
be asked about later, and a module variable has no "unbound" state. A cheap form:
only names that are deleted, or bound by a `global` def alone, get a check on
their reads; all others stay as they are.

## Fixed

2026-12-25, commit PENDING-COMMIT, for a module that mentions NameError
(PySubUnbound): a name that cannot be bound where a `try` with that handler reads
it raises there, and the reads of one that may be, or is deleted, are checked.
A program without NameError in it still reads the old value; CPython stops there.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
