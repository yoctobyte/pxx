---
track: N
prio: 25
type: bug
blocked-by: []
summary: "`p.x = 5` on a namedtuple stores; CPython raises AttributeError: can't set attribute."
status: done
---

# A namedtuple field can be assigned

The fields are ordinary attributes of the class `compiler/pysub.inc` writes, a
second copy beside the tuple's items, so after `p.x = 5` `p.x` and `p[0]` differ.
Either refuse the store (mark the class, check at the static store and in
`pydynattr_set`) or make the fields read items.

## Fixed 2026-12-23

Every store raises AttributeError, static or dynamic: the class text has the marker
`__pxxfrozen__` that frozen dataclasses use. Also: a subclass whose `__init__` does
not call super().__init__ had empty fields; the token pass adds the call.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
