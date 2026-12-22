---
track: N
prio: 50
type: bug
status: backlog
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
