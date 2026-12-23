---
track: N
prio: 58
type: bug
status: backlog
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
