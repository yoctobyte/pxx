---
slug: bug-n-a-subclass-only-method-on-an-inherited-self-result-is-refused
track: N
prio: 45
type: bug
status: done
owner: ""
created: 2026-12-23
tags: [nilpy]
blocked-by: []
summary: "`Q().me().st(1)` where the inherited `me` returns self and only Q has `st`: 'P has no method .st()' at compile time; for a classmethod an AttributeError at run time in some programs. Measured 2026-12-23."
---

# A subclass-only method on an inherited method's self result is refused

```python
class P:
    def me(self):
        return self
class Q(P):
    @staticmethod
    def st(a, b=2):
        return a, b
    @classmethod
    def cl(cls, a, b=2):
        return cls.__name__, a, b
print(Q().me().st(1))     # error: P has no method .st()
print(Q().me().cl(1))
```

## Fixed

A method the static class lacks but a subclass declares is dispatched at run
time (`PySubclassHasMethod`), and can be read as a value too (`PyBindMethOf`,
shared by both dynamic getters). The method table marks class-level methods
(`RTTI_METH_FLAG_CLASSLEVEL`), so a run-time call or read through an INSTANCE
binds the class: `getattr(obj, "a_classmethod")(..)` got the instance as `cls`
and crashed.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
