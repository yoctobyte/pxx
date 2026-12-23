---
track: N
prio: 45
type: bug
status: backlog
owner: ""
---

# A class that is someone's second base has no attributes of its own

```python
class R: pass
class M1:
    k = 1
class M2(R, M1): pass
print(M1.k, M2.k, M1().k)     # CPython: 1 1 1    pxx: 0 1 0
```

Silent. A second base is flattened into its hosts (PyClsUsedAsMixin) and its own
class statement is stepped over in PyParseClass, so `$clsattr.M1.k` is
declared and never given its value. The class statement has to run the
initialisers of the attributes, at least. Check whether a method called on an
`M1()` works while at it.
