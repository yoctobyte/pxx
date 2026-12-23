---
track: N
prio: 30
type: feature
status: backlog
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
