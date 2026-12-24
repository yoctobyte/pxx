---
slug: bug-n-a-field-keeps-its-int-type-when-the-class-is-called-as-a-value
title: "class T: self.a = a stays an int field when T is also constructed through a variable with a str"
track: N
type: bug
prio: 30
status: done
owner:
created: 2026-12-24
found-by: pxx-nilpy (runtime half)
tags: [nilpy, inference]
blocked-by:
summary: The constructor's parameter widens to a Variant when the class is used as a value, its field does not. Loud (TypeError), not silent.
---

```python
class T:
    def __init__(self, a):
        self.a = a
c = T
print(T(1).a)
print(c("text").a)     # TypeError: expected a number, got str
```

CPython prints `1` and `text`. Without the direct `T(1)` it works, and so does
the same shape with a `def` in place of the class.

The constructor arm in `pyparser.inc` (`if (not fieldsOnly) and isCtor and
PyClassKinUsedAsValue(ci)`) widens the parameters in the second pass only. The
fields-only pass before it types `self.a` from the parameter as inferred from
the direct calls.

Dropping `not fieldsOnly` there is not the fix as it stands:
`PyClassUsedAsValueEx` counts an annotation (`x: T`) as a value use, so every
annotated class would get Variant fields. The field pass needs a scan that
leaves annotations out.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
