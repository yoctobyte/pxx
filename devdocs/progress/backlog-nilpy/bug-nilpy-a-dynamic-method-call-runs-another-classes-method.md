---
track: N
prio: 70
type: bug
blocked-by: []
summary: "t.go(x, y) on a receiver of unknown type leaves out the classes whose go() does not take two arguments. With one candidate left it is called without testing the receiver's class: a Pascal class's method runs on an object of another class. Python classes: the extra argument is dropped. CPython: TypeError."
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
