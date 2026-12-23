---
track: N
prio: 28
type: feature
status: backlog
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
