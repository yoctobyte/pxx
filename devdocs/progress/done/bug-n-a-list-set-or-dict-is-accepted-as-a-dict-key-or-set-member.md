---
track: N
prio: 40
type: bug
status: done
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

## Fixed 2026-12-22

PyUserObjUnhashable answers by FKind, and for dict and bytearray. The tuple
producers had already been swept for pylist_eq; a probe over the pylib ones
(test_nilpy_a_list_set_or_dict_is_unhashable) found none untagged. The text is
`unhashable type: 'list'`, without 3.14's longer prefix.

Fixed with it, all found by the same probes:

- a set was a linear scan: 20000 `add` plus 20000 `in` took 7.1 s, now 0.01 s
  (PySetFind, a lazy hash index on TPyList; under --threadsafe only writers
  build it);
- a dict keyed by a function, a bound method or bytes stored the entry and
  never found it; two equal frozensets hashed by element order;
- `<`, `<=`, `>`, `>=` on two sets compared them as lists (`{1, 9} <= {2, 3}`
  was True);
- `set.remove` of an absent member raised ValueError, not KeyError;
- `hash(obj)` was not what `__hash__` returned.

## Log
- 2026-12-22 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
