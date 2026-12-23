---
track: N
prio: 25
type: bug
blocked-by: []
summary: "`p.x = 5` on a namedtuple stores; CPython raises AttributeError: can't set attribute."
---

# A namedtuple field can be assigned

The fields are ordinary attributes of the class `compiler/pysub.inc` writes, a
second copy beside the tuple's items, so after `p.x = 5` `p.x` and `p[0]` differ.
Either refuse the store (mark the class, check at the static store and in
`pydynattr_set`) or make the fields read items.
