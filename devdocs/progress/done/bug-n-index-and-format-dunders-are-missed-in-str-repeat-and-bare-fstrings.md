---
track: N
prio: 35
type: bug
status: done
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

## Fixed

str/list repeat asks __index__; a bare hole goes through format(x, '') when some class declares __format__, and `!s` stays str(x). The wording of the TypeError for obj * 2 is unchanged. Found along the way: KeyError and IndexError were not LookupErrors, ZeroDivisionError and OverflowError not ArithmeticErrors, IndentationError not a SyntaxError, so `except LookupError` missed them. Tests: test_nilpy_a_bare_fstring_hole_asks_format, test_nilpy_lookup_and_arithmetic_error_catch_their_subclasses.

Commit: PENDING-COMMIT

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
