---
track: N
prio: 50
type: bug
status: done
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, dispatch, segfault]
blocked-by: []
summary: "`x.make(1)` on an untyped receiver whose class has NO `make`, in a program where another class declares one with exactly that arity, SEGFAULTS or runs the other class's body. CPython raises AttributeError. Older than 2026-12-22 (1c111634b8 does it)."
---

# A method the receiver's class lacks segfaults instead of raising

```python
class I:
    def make(self, n):
        return "I.make" + str(n)
class N:
    pass
def t(x):
    try:
        return x.make(1)
    except AttributeError:
        return "AE"
print(t(I()))       # I.make1
print(t(N()))       # CPython: AE    pxx: SIGSEGV
```

## Mechanism

PyParseVariantMethod's innermost arm hard-casts the receiver to the class the
name resolved to (`hitCi`). The checked form, `recv is hitCi ? static call :
pydyn_meth<n>`, is built only when the call site fills defaults or in an
imported module (the `dynFbProc` block); an exact-arity call in the main program
takes the cast unchecked. That was a decision, recorded in the comment there.

## What a fix has to weigh

Checking every such call makes its result a Variant (the fallback arm's type)
and adds a class compare per dynamic call. A cheaper shape: keep the static
type and make the false arm a raise (pydynattr_no_method) when every class that
declares the name is already an arm of the chain. Measure on a
method-call-dominated program first.

## Fixed 2026-12-22

The resolved arm unboxes through `pyvarobj_meth`, which raises when the
instance's class has no such method; the arm's static type is unchanged. A
name that is also a field or reachable by `__getattr__` in some user class
takes the run-time dispatcher instead, so `self.make = lambda n: ...` works.
Cost on a loop of nothing but dynamic calls (9M): about 1.12 s to 1.20 s user,
on a loaded machine. AttributeError texts name `list`, not `TPyList`.
Test: test_nilpy_a_method_the_receiver_class_lacks_raises.

## Log
- 2026-12-22 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
