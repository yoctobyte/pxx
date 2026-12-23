---
track: N
prio: 30
type: feature
status: done
owner: ""
---

# `del o.x` is refused

"del is supported on a dict subscript, a list index, ..." is a compile error for
`del self._cache`, the usual partner of `hasattr(self, "_cache")`. With the
assigned flag of compiler/pyhasattr.inc it can be lowered: ask for x, clear
`o._pxx_has_x` and drop the value. A read of `o.x` afterwards has to raise, so
every read of a name that is deleted somewhere needs the check, not only those in
a try. A class attribute of the same name shows through again in CPython.
Also refused: `hasattr(os, "name")` ("undefined variable (os)"), while
`hasattr(os, "sep")` works.

## Fixed

Lowered in compiler/pyhasattr.inc: the attribute is checked, its value dropped
(None) and its flag cleared; every read of a name that is deleted somewhere is
checked. In a try that catches AttributeError a conditional read
(`if c: return self.v`) is checked now too. Still refused: a name that a class
binds in its body as well, `del a.x, a.y`, and a program with a computed setattr
or its own __setattr__/__getattr__/__dict__. `hasattr(os, "name")` is not done.
Test: test_nilpy_del_of_an_object_attribute.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
