---
slug: bug-n-an-abstract-class-called-through-a-variable-is-made
title: an abstract class called through a variable is made
track: N
type: bug
prio: 45
status: done
owner: unassigned
created: 2026-12-30
found-by: nilpy tests of metaclasses
tags: [nilpy, classes, abc]
blocked-by: []
summary: `for c in (C,): c()` with an abstract C makes an object; `C()` raises TypeError as it should.
---

`C()` with a method left abstract raises CPython's TypeError: the compiler sees
the class (`PyAbstractLeft` in compiler/pyparser.inc). Called as a value it is
constructed:

```python
import abc

class C(abc.ABC):
    @abc.abstractmethod
    def g(self): ...

def make(c): return c()

make(C)      # CPython: TypeError; here: an object
```

The construction of a class value has to know the words. One way: the class's
entry for construction (`_pxx_make`, or the thunk that stands for its
constructor) raises when `PyAbstractLeft` has something to say.

## Fixed

commit PENDING-COMMIT. A class with abstract methods left registers their names when
its module starts (`pyabstract_note`); a class value that is called looks there first.
Test: `test_nilpy_an_abstract_class_made_through_a_variable`.

## Log
- 2026-12-31 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
