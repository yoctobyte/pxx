---
track: N
prio: 25
type: feature
blocked-by: []
summary: "`vars(o)` / `o.__dict__`, `A.__mro__`, `A.__bases__`, `A.__module__` and `e.__cause__` are absent."
status: done
---

# Introspection attributes

Each fails loudly. `__dict__` as a read-only snapshot covers most uses
(`vars(self)`, `print(o.__dict__)`); `self.__dict__.update(kw)` needs the dynamic
store. `__cause__`/`__context__` need a slot on the exception object.

## Fixed 2026-12-23

`o.__dict__` and `vars(o)` (a store, `update` or `setdefault` through it reaches
the object; removing an entry raises and names `del o.name`),
`A.__bases__`/`__mro__`/`__base__`, `e.__cause__`/`__context__`.

Along the way: `type(o).x` was a parse error in an expression, and
`self.__class__.n = v` stored to the object instead of the class. Both are now
an attribute of the run-time class. Builtin exceptions print as
`<class 'ValueError'>`, not `__main__.ValueError`.

Left, each loud: the bases of a class with several bases or over a builtin
container (the runtime record does not hold the order), `A.__module__`,
replacing `__dict__` whole. Quiet: a declared field not assigned yet is in
`__dict__` with its zero value, and an exception raised by the runtime itself
(`1/0`) inside a handler has `__context__` None.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
