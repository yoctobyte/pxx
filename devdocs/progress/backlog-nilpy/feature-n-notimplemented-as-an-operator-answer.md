---
track: N
prio: 45
type: feature
status: backlog
owner: ""
summary: "`return NotImplemented` in an operator method is `undefined variable`; CPython then asks the other operand, and raises TypeError (or answers identity for ==) when neither knows."
---

# `NotImplemented` is not known

    class V:
        def __eq__(self, o):
            if isinstance(o, V): return self.n == o.n
            return NotImplemented          # undefined variable (NotImplemented)

It is the usual last line of an operator method, so ordinary classes do not
compile. What CPython does with the answer:

- arithmetic: the reflected method of the right operand (`__radd__` ...), then
  `TypeError: unsupported operand type(s) for +: 'V' and 'int'`;
- `<` and the like: the mirrored method, then `TypeError: '<' not supported
  between instances of 'V' and 'int'`;
- `==`: the mirrored `__eq__`, then identity; `!=` the opposite;
- `+=`: `__iadd__` then `__add__`.

Two halves. Run time: PyVarUserArith, PyUserObjBoolDunder and PyUserObjEq in
pylib.pas call the method and take what it gives. Compile time: the static
dispatch calls it directly; only a method whose body names NotImplemented needs
the check, so nothing else gets slower. A call written out, `a.__eq__(b)`, gives
the value itself.

`lib/rtl/mimic_datetime.py` raises the TypeError itself for want of it.
