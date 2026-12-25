---
slug: feature-n-vars-of-a-class-and-its-functions-by-name
title: vars(cls), cls.__dict__ and getattr(cls, name) of a plain method
track: N
type: feature
prio: 45
status: done
owner:
created: 2026-12-25
found-by: pxx nilpy
tags: [nilpy, reflection]
blocked-by:
summary: vars(cls) raises AttributeError; the class attributes are known at run time, but a plain method cannot be fetched from a class by its text, so a dict of them would leave the methods out.
---

Registries built in `__init_subclass__` walk the class:

```python
def __init_subclass__(cls, **kw):
    cls.fields = {k: v for k, v in vars(cls).items() if isinstance(v, Field)}
```

`TypeError`/`AttributeError: type object 'User' has no attribute '__dict__'`.

The attributes are in `PyClsAttrAddrStore` (what `dir()` walks, pylib.pas
`PyDirClass`) and `pydynattr_look` reads them from a class reference. What is
missing is a function value for a method that is no classmethod: the RTTI has its
code address, but the value has to carry its signature (`PYSIG`, the
`RTTI_METH_FLAG_HASSIG` word) and take self as its first argument, as the
compiled `C.m` does. Leaving the methods out silently is not an option: a walk
that collects `callable(v)` would find none.

Wanted: own names only (not the bases'), in the order of the class body.

## Fixed

PENDING-COMMIT: `PyClsVars` and `PyUnboundMeth` in pylib.pas. A plain method read
off a class value is one lasting object per method (`TPyBuiltinMethod.FMeth`)
that takes self as its first argument. The class's attributes come first, then
its methods, each in body order (CPython interleaves them).

Found on the way and fixed: a store through a class value into a list or dict
slot kept no reference (`PyStoreByKind`); a base's method that names a subclass
below it wrote a variant into the subclass's typed slot; `U.x` of a descriptor
crashed.

Left: `c.add(n, 5)` through a class value, where `add` is the only method of
that name and has typed parameters or `*args`, raises AttributeError;
`getattr(c, "add")(n, 5)` works.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
