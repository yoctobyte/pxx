---
track: N
prio: 45
type: bug
status: done
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, fields, typing, silent]
blocked-by: []
summary: "`xs[0].y = [2, 3]` where the constructor set `self.y = \"a\"`: the field stays a str, the list's handle goes into the string slot and printing it emits raw heap bytes, rc 0. `p.y = [2, 3]` on a named receiver widens and is right. Older than 2026-12-22 (1c111634b8 does it)."
---

# A store through an element does not widen the field it lands in

```python
class P:
    def __init__(self):
        self.y = "a"
xs = [P(), P()]
xs[0].y = [2, 3]
print(xs[0].y)      # CPython: [2, 3]    pxx: raw heap bytes
```

The field type pre-pass widens for `self.y = ...` and for a store through a
NAMED receiver (test: `p = P(); p.y = [2, 3]` prints [2, 3]). A store whose
receiver is a subscript is not seen by it, and PyMakeAttrStore's one-layout arm
then writes the value into the declared slot without a kind check. Either the
pre-pass scans these receivers too (any `].name =`, keyed on the name alone, as
its other scans are), or the store refuses/raises on a kind it cannot hold.
See also refactor-n-the-field-type-pre-pass-asks-one-question-in-six-places.

## Fixed 2026-12-22

PyFJJoinForeignStores takes any chain of names, subscripts and calls that ends
in an attribute. Also: `mk(x).k = v` and `mk(x).k op= v` did not parse at all
("expected expression"); PyParseCallRecvStore handles them, evaluating in
CPython's order. A CHAINED assignment to such a target is still refused.
Tests: test_nilpy_an_element_store_widens_the_field,
test_nilpy_a_store_through_a_call_result_receiver.

## Log
- 2026-12-22 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
