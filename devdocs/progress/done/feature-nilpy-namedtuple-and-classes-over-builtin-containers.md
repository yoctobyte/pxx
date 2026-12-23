---
track: N
prio: 45
type: feature
blocked-by: []
summary: "collections.namedtuple and typing.NamedTuple are absent, and a class over list/dict/set/tuple ignores its constructor arguments and, through a variant, its own dunders."
status: done
---

# namedtuple, NamedTuple, and classes over the builtin containers

`namedtuple` was an undefined name. `class S(set): pass; S([1])` built an empty
object, `class V(tuple)` with a `__new__` was refused, and `__getitem__`,
`__len__`, `__contains__`, `__add__`, `__eq__`, `__lt__`, `__missing__` of a class
over a builtin were not asked when the object sat in a list or a parameter.

## Fixed

`compiler/pysub.inc`, a token pass at the end of lexing: a namedtuple becomes a
class over tuple with fields; a class over a builtin gets the `__init__` its base
has; `super().__init__(..)` and `list.__init__(self, ..)` fill the object. In
pylib every dunder dispatch on a variant first asks a class over a builtin
(`PyVarSubObj`). `Counter(a=1)` and `OrderedDict(a=1)` came along.

Tests: test_nilpy_namedtuple*, test_nilpy_subclass_a_builtin_container*,
test_nilpy_builtin_subclass_*.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
