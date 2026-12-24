---
slug: feature-n-a-class-statement-inside-a-def-is-refused
title: a class statement inside a def is refused
summary: >
  `def make(): class P: ...` fails at compile time with `expected expression`
  on the `class` keyword. A function-local class (a factory, a test fixture, a
  one-off exception type inside a test) has no lowering at all. It is a clean
  refusal, not a wrong value, but the message does not say what is missing.
track: N
type: feature
prio: 30
owner: unassigned
status: done
status-note: "2026-11-11: the refusal now names the construct (test_nilpy_a_class_statement_inside_a_def_is_refused_fail.py); the lowering is still open."
---

## Repro (2026-11-11, wt2 tree based on 1c6f046ff4)

```python
def make():
    class P:
        def __init__(self, v):
            self.v = v
    return P(3)
print(make().v)        # CPython: 3
```

```
pascal26:2: error: expected expression
  near: make ( ) :   >>> class P :
```

Found while writing a leak probe: `def f(): class E(Exception): pass` inside a
test helper, which is the most common real use (lekkerzeilen's `tests/` has
several, per bug-n-a-nested-class-is-hoisted-to-module-scope-and-is-not-an-
attribute-of-its-enclosing-class).

## Notes

- A nested class in a CLASS body is hoisted to module scope (the ticket named
  above). The cheapest route here is the same hoist: register the class at
  module level under a hidden unique name, and bind the local name to the
  class reference inside the def. That is wrong only when the class body reads
  the def's locals or when two calls must produce distinct class objects. Both
  are rare and could be refused by name.
- Until then, at least the message should name the construct ("a class
  statement inside a def is not supported; move it to module level") rather
  than "expected expression".

## 2026-12-22: classes that capture nothing work

The same token pass moves a def-local class to module level under a hidden
name (repr and `__qualname__` still say `make.<locals>.P`) when nothing can
tell. STILL REFUSED, by name: a body that reads a local or parameter of the
enclosing def, a class-level value that is not an immutable literal, a store to
a class attribute through the class, a name bound twice in the def, a
conditional pair (`if a: class P .. else: class P ..`). Visible difference: two
calls of the def give the same class object.
Test: test_nilpy_a_class_inside_a_def. The capture case is what stays open.

## 2026-12-23: classes that capture

`PySubCaptureClass` (compiler/pysub.inc) turns the names the methods read of the
enclosing defs into attributes that every construction sets: `Counter()` is
`Counter(n)`, and `return Counter` hands out a lambda that adds them. Test:
test_nilpy_a_class_in_a_def_that_reads_its_names. Still refused by name: a
captured name bound again after the class (or in a loop around it), one read at
class level or in a default, a base class that itself captures, a class or
static method that captures. `isinstance(x, C)` outside the def, with C the
returned value, sees a lambda and not a class.

## Fixed

PENDING-COMMIT: a class-level value that is no literal (`items = []`, `val = v`)
is evaluated at the class statement and given to each instance, or put into the
class behind the statement when the class is a base or is read by its name
(PySubLocalVal). Enum members with auto(). Test:
test_nilpy_a_class_in_a_def_with_computed_values.

Still refused by name: a computed value in a class that is also handed out as a
value and named, a base that captures. A class that captures and is returned is
a lambda to the caller: no `__name__`, no isinstance.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
