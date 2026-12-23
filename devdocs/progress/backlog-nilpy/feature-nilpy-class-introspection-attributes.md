---
track: N
prio: 25
type: feature
blocked-by: []
summary: "`vars(o)` / `o.__dict__`, `A.__mro__`, `A.__bases__`, `A.__module__` and `e.__cause__` are absent."
---

# Introspection attributes

Each fails loudly. `__dict__` as a read-only snapshot covers most uses
(`vars(self)`, `print(o.__dict__)`); `self.__dict__.update(kw)` needs the dynamic
store. `__cause__`/`__context__` need a slot on the exception object.
