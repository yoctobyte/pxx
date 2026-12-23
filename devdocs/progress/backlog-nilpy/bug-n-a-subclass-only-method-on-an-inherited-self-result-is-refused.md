---
slug: bug-n-a-subclass-only-method-on-an-inherited-self-result-is-refused
track: N
prio: 45
type: bug
status: new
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
