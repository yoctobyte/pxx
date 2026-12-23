---
track: N
prio: 35
type: bug
status: backlog
owner: ""
---

# `__index__` in `str * obj`, `__format__` in a bare `f"{obj}"`

Found while making `__index__` work everywhere an int is wanted (batch 18).

```python
class A:
    def __index__(self): return 2
    def __format__(self, s): return "F" + s
a = A(); xs = [a]
print("ab" * xs[0])    # abab; pxx: TypeError (loud)
print(f"{a}")          # F;    pxx: <__main__.A object at ..> (silent)
print(xs[0] * 2)       # TypeError in both; pxx words it "expected a number, got object"
```

`f"{xs[0]}"` and `format(a)` are right: only the statically typed operand with
no format spec goes to str() directly.
