---
track: N
prio: 60
type: bug
status: done
owner: ""
---

# A class that is someone's second base cannot be used on its own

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

## Fixed

A second base that is also constructed somewhere, or is the only base of a class that calls super(), is compiled as an ordinary class besides being replayed into its hosts (PyClsMixinAlone). The other second bases get their class attributes initialised. issubclass sees second bases and takes class values (pyissubclass_v); isinstance with a type held in a variable sees them too. Test: test_nilpy_a_second_base_class_used_on_its_own.

Commit: PENDING-COMMIT

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
