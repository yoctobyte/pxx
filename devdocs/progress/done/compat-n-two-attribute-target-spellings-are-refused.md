---
track: N
prio: 30
type: compat
blocked-by: []
summary: "Two legal Python target spellings are REFUSED at compile time (loud, not wrong): an attribute as a for-loop target (`for b.s in range(3):` -> `expected 'in' before '.'`) and an attribute of a SUBSCRIPT inside an unpack target list (`xs[0].s, xs[1].s = 5, 6` -> `expected '=' before ','`). Both are rare spellings; the plain-name, attribute-of-name and subscript targets all work."
status: done
---

# Two attribute target spellings are refused

Found 2026-09-24 (frankb-12) varying the receiver shapes of the unpack/chain
store group. Measured at HEAD against CPython 3:

```python
def forloop(b):
    for b.s in range(3):      # pxx: expected 'in' before '.'
        pass
    print(b.s)                # CPython: 2

def inlist(xs):
    xs[0].s, xs[1].s = 5, 6   # pxx: expected '=' before ','
    print(xs[0].s, xs[1].s)   # CPython: 5 6
```

Loud refusals, so compat rather than a bug: nothing compiles wrong. Ranked on
how much real code uses them, which is little: measured 2026-09-24, ZERO
occurrences of either across 195 `.py` files (`/home/neo/lekkerzeilen` and
`/home/neo/projects/uforth`, line-grep for `for <name>.<attr>` and for
`<name>[...].<attr> , ... =`; a multi-line target list would escape the grep). The unpack target
parser already handles `name.attr` and `name[...]`; the second shape is the
composition of the two. The for-target parser takes names and nested groups only.

## Half done 2026-12-22

The unpack half: any chain of attributes and subscripts is a target now
(test_nilpy_an_unpack_stores_through_any_target_chain). Open: `for b.s in ...`
and `for xs[1] in ...`, still refused by name.

## Fixed 2026-12-23

The for half: PyForTargets binds a hidden name and stores it first in the body. Test: test_nilpy_a_for_loop_stores_into_an_attribute_or_item.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
