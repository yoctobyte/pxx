---
slug: feature-n-metaclasses-fixed-at-compile-time
title: "Metaclasses, the form that is fixed at compile time"
track: N
type: feature
prio: 85
status: done
owner: ""
created: 2026-12-29
found-by: pxx nilpy
tags: [nilpy]
blocked-by: []
summary: "class M(type) and class C(metaclass=M): copied in as class methods, run after the class statement."
---

# Metaclasses, the form that is fixed at compile time

`class M(type)` and `class C(metaclass=M)` are refused ("unknown base class
type"). Owner, 2026-12-29: yes, the simple form that is fixed at compile time,
with pygments, yaml and inflect as the targets.

What the libraries do (`/data/tmp/testtmp/nilpylibs1`):

- `__call__(cls, *a, **k)`: a singleton or a cache in front of the constructor
  (dateutil, inflect, pygments' lexers, typing_extensions);
- `__init__(cls, name, bases, ns)`: registers the class (yaml);
- `__new__(mcs, name, bases, ns)`: fills in attributes, before or after
  `type.__new__` (pygments' styles, jinja2, pyrsistent, h11);
- plain methods, `__iter__`, `__len__`, `__contains__`, `__repr__`,
  `__instancecheck__` for the class itself.

Plan, a token pass: a metaclass is known by its name. Its methods are copied
into each class that names it as class methods. `type.__call__(cls, ..)` and
`super().__call__(..)` are the plain construction. The bodies of `__init__` and
`__new__` run right after the class statement, and after that of each subclass,
with the class, its name, its bases and a dict of its attributes; what
`__new__` changed in the dict is stored on the class.

Not part of it: a metaclass chosen when the program runs.
## Plan

`compiler/pymeta.inc` makes `class M(type)` a plain class whose defs are class
methods, and `class C(B, metaclass=M, k=v)` a class with M as an extra base plus
a call of M's hook behind the class statement (and behind each subclass).
`lib/rtl/mimic__pxxmeta.py` has `type.__call__`, `type.__new__` and the
operators a class answers through its metaclass.

Left: a class made at run time, `type(name, bases, ns)` inside a def (pygments,
mako, mutagen, pytz); `C.__bases__` and `C.__mro__` show the metaclass, and
instances see its methods.

## Fixed

2026-12-30, commit PENDING-COMMIT. The compile-time form works as planned above;
`type(name, bases, ns)` with a class made when the program runs warns at compile
time and raises NotImplementedError when it is reached. pygments still waits for
`globals()`.

## Log
- 2026-12-30 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
