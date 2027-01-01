---
slug: bug-n-a-method-that-setattr-put-over-one-of-the-class-is-passed-by
title: "A method that setattr put over one the class has is passed by in a direct call"
track: N
type: bug
prio: 40
status: done
owner: ""
created: 2027-01-01
found-by: pxx nilpy, pytz's LazyList
tags: [nilpy, classes, setattr]
blocked-by: []
summary: "`setattr(A, name, f)` with a computed name works for a new name and for a dunder asked at run time; `a.own()`, `str(a)` and `y.append(..)` with a receiver whose class is known still run the method the class was written with."
---

```python
class A:
    def own(self): return "own"

class L(list): pass

for n in ("__str__", "own"):
    setattr(A, n, lambda s: "set")
for n in ("append",):
    setattr(L, n, lambda s, v: print("mine", v))
a = A()
print(a.own(), str(a))      # CPython: set set      pxx: own <__main__.A object at ..>
L().append(3)               # CPython: mine 3       pxx: appends
```

A literal name (`A.own = f`) is handled by the whole-program passes. Here the
name is a value. `setattr(C, n, ..)` anywhere with a class as its first
argument could make the calls on C and the classes over it dynamic.

## Fixed

2027-01-01, commit PENDING-COMMIT. PySubReassigned also takes the methods a `setattr(C, n, f)` with a computed name
can reach: all of C's, or those `for n in ("a", "b")` lists; C by its name, or as
what a def is called with (`patch(C, "m", f)`, `@traced`, `@only("m")`). A
`super().m(..)` calls what stands in the class now.
Test: test_nilpy_setattr_with_a_computed_name_over_a_method.

Left: dunders put there that way (`str(a)`), a method of a builtin base
(`append` of a class over list), a class of another module, and a staticmethod
in `C.__dict__`, which is an instance of FunctionType here.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
