---
track: N
prio: 28
type: feature
status: done
owner: ""
---

# enum: the forms that are refused

`compiler/pyenum.inc` with `lib/rtl/mimic_enum.py` covers Enum, IntEnum, StrEnum,
Flag, IntFlag, auto, unique, mixed-in int and str, `_missing_`, tuple members with
`__init__`, methods, and memberless bases. Refused at compile time, each with its own message:

- `Enum("Name", "A B")`, the functional form
- `__new__` in an enumeration (`__init__` works)
- mixing in anything but int and str
- several members on one line (`A, B = 1, 2`)

## 2026-12-23: functional form done

`PySubEnums` (pysub.inc) writes `C = Enum("C", names)` as a class when the names
are written out (string, list, tuple, pairs, dict, `start=`), for Enum and
IntEnum, and splits `A, B = 1, 2`. Still refused by name: names in a variable, a
class name other than the variable, StrEnum/Flag functional form,
`A, B = range(2)`, `__new__`, mixing in anything but int and str.

## Fixed

PENDING-COMMIT: `__new__` (as `o = object.__new__(cls)`, stores, `return o`),
`_generate_next_value_`, `A, B = range(2)`, float mixed in, a member's tuple
without brackets for `__init__`. Test: test_nilpy_enum_new_and_generated_values.
Still refused by name: names in a variable, StrEnum/Flag in the functional form.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
