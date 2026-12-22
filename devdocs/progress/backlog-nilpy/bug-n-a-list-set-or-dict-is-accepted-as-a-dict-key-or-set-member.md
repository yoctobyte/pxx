---
track: N
prio: 40
type: bug
status: backlog
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, dict, hash]
blocked-by: []
summary: "`{[1]: 1}`, with a list, set or dict as the key, is accepted where CPython raises TypeError (unhashable type). `except TypeError` around it, the usual memoise fallback, never runs."
---

# A list, set or dict is accepted as a dict key

```python
def lit(o):
    return {o: 1}
for o in [[1], {1}, {}, (1, [2])]:
    try:
        print(lit(o))
    except TypeError:
        print("TypeError")      # CPython: every row    pxx: none
```

PyVarHashKey hashes every TPyList by content, because a tuple is a TPyList too,
and raises only for a user class with `__eq__` and no `__hash__`. FKind tells
them apart, so the check belongs there. Before adding it, prove that every
tuple-producing path sets the tuple kind and that no pylib routine keys a dict
or set on a list internally: a mis-tagged tuple would turn a working program
into a TypeError. CPython's text is
`cannot use 'list' as a dict key (unhashable type: 'list')`.
