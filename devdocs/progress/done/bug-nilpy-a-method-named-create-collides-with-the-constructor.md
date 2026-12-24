---
track: N
prio: 60
type: bug
blocked-by: []
summary: "A user method `def create(self)` shares the internal name `create` with `__init__` (PyMethodName): the call returns None or a garbage number, silently."
status: done
---

# A method named `create` collides with the constructor

```python
class A:
    def __init__(self):
        self.x = 1
    def create(self):
        return "mine"
class B:
    def create(self):
        return "b"
print(A().create(), B().create())
```

CPython prints `mine b`. Here it is `None 734003280`: `PyMethodName` registers
`__init__` as `create`, so the user's own `create` becomes a second
constructor (`isCtor := name = 'create'`).

`dir()` hides the name `create` of a class for the same reason; when this is
fixed, `PyDirClass` in pylib must list the user's method under its own name.

## Gate

The program above, the same through a variant receiver, `getattr(o, "create")`,
an inherited `create`, and a classmethod `create(cls)` (a factory).

## Fixed

2026-12-24, commit PENDING-COMMIT. A Python class keeps its constructor under
`__init__` (UCtorName, UMemberNameMatch); a Pascal class asked for `__init__`
answers its Create, in the RTTI too. Test: test_nilpy_method_named_create.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
