---
track: N
prio: 50
type: bug
status: done
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, scope, classes, silent]
blocked-by: []
summary: "`def f(A): return A()` where a class A exists constructs the module's A, not the argument. Silent wrong value. Same through a module alias: `k = A` and `def f(k): return k()`."
---

# A parameter named like a class constructs the class

```python
class A:
    v = 1
class B:
    v = 2
def f(A):
    return A().v
print(f(B))        # CPython: 2    pxx: 1
```

PyIsExactCtorName answers from the class table and never asks whether a
parameter of the enclosing def has the name. The construction intercept in the
factor parser and the statement-level one both use it, and so does type
inference (PyInferExprType's ctor arm): fixing only the intercepts leaves the
result typed as class A. The three need one token-level question, "is this name
a parameter of an enclosing def here" (PyFJEnclosingDef + PyHeaderHasParam).

Do NOT fix the alias half by counting parameters in PyTokIsBindOf: that drops
the alias from the table and `class P(k)` stops compiling (tried 2026-12-22).

## Fixed 2026-12-22

PyParamOverClass (pylexer.inc): the body reads a local copy under a name no
class has; a lambda parameter and a local of such a name are renamed. A def
that REBINDS the parameter is left alone, as is a lower-case imported name.
Found on the way and fixed: a lambda could not capture a local with a capital
in its name (its lift folded the case).
Tests: test_nilpy_a_parameter_named_like_a_class,
test_nilpy_a_local_or_annotated_parameter_named_like_a_class,
test_nilpy_a_lambda_captures_a_capitalised_local.

## Log
- 2026-12-22 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
