---
track: N
prio: 45
type: feature
status: done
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

## Fixed

2026-12-24, PENDING-COMMIT. `NotImplemented` is a value (pynotimplemented in
pylib.pas). The token pass notes the operator methods whose body names it
(PySubNotImpl, compiler/pysub.inc): those return any value and take any
operand, and the operator on such an object runs on variants
(PyNotImplOperands), where the other operand gets its turn. Programs without
it compile as before. Tests:
test_nilpy_an_operator_method_answers_notimplemented,
test_nilpy_notimplemented_does_not_leak. Left: a refused `+=` says `+`.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
