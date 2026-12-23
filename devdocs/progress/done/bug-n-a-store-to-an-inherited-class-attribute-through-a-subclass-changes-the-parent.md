---
track: N
prio: 58
type: bug
status: done
owner: ""
---

# `V.b = 1` on an attribute V inherits changes the parent's

```python
class U:
    b = 0
class V(U):
    pass
V.b = 1
print(V.b, U.b, V().b, U().b)    # CPython: 1 0 1 0    pxx: 1 1 1 1
```

Silent. There is one shared slot, the declaring class's, and `V.b` resolves to
it for reads and stores alike. Python's store gives V an attribute of its own.

Idea: a store `V.b = ..` found in the token index (PyIndexAttrStores) where V
does not declare `b` but an ancestor does is a REDECLARATION in V, initialised
from the ancestor's value; PyClsAttrRedeclaredInChain and FindClassVar already
handle those. Between class creation and the first store, V.b must still follow
later stores to U.b, so the slot needs a "not set yet" state.

## Fixed (2026-12-23)

A token pass, `PyOwnLower` in compiler/pyclsown.inc, gives the subclass a
declaration of its own. Until it has made a store, a store to the parent's is
passed on to it. `cls.b += 1` in a classmethod counts per class as well.

Fixed on the way, all silent: with `b` declared by both classes, `V.b = 1` left
`V().b` at 0 (a store through a class name counted as an instance's); a class
attribute overridden in ANOTHER module than its base was not seen by the base's
methods once anything stored the base's.

Still shared: a store through any other variable that holds a class, a
`cls.b = ..` in the base's module for a subclass in another module, and
`for V.b in ..`.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
