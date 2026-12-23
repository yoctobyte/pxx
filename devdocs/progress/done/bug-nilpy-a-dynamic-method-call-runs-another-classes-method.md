---
track: N
prio: 70
type: bug
blocked-by: []
summary: "t.go(x, y) on a receiver of unknown type leaves out the classes whose go() does not take two arguments. With one candidate left it is called without testing the receiver's class: a Pascal class's method runs on an object of another class. Python classes: the extra argument is dropped. CPython: TypeError."
status: done
---

# A dynamic method call runs another class's method

- **Type:** bug (wrong code, memory unsafe) -- **Track N**, the dispatch over a
  Variant receiver.

Two Pascal classes in one unit, `One.go(const a, b: Variant)` and
`Two.go(const a: Variant)`, each writing its own name:

```python
import 'wrongcls_a.pas' as w
def f(t):
    t.go("x", "y")
f(w.One())      # One.go
f(w.Two())      # One.go   <- run on a Two; must be a TypeError
```

With the classes written in Python the right method runs, but it is given one
argument and the other is dropped; CPython raises TypeError
(`Two.go() takes 2 positional arguments but 3 were given`).

Found in lib/pcl/tkinter.pas: `tree.selection_set(a, b)` on a Treeview ran
Listbox.selection_set. The same call shows a second thing: a Pascal method that
is ONLY declared `{$PYSTAR}` is not a candidate there, since ProcPyStarIdx is
filled in on first use (PyPascalStarIdx). The facade has plain overloads beside
the star ones for that reason.

## Fixed

2026-12-23, PENDING-COMMIT. When a class of the program has the method and
cannot take the call (PyMethRefusesArity), the run-time dispatcher answers and
that class is no arm; PyHostCall raises CPython's TypeErrors for a surplus and
for missing arguments, and picks a Pascal overload by its count. A method that
is only `{$PYSTAR}` is reached the same way. Tests:
test_nilpy_a_method_call_with_the_wrong_argument_count,
..._a_method_call_missing_arguments_names_them,
..._a_pascal_method_of_another_class_does_not_run.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
