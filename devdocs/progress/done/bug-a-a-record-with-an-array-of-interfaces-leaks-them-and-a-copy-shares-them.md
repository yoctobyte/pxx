---
summary: "a record with `array[0..1] of IFoo` never released them, and assigning the field did not count"
type: bug
prio: 75
track: A
---

# a record with `array[0..1] of IFoo` never released them, and assigning the field did not count

**Status: fixed 2026-12-25 (dupwt).** The layout
descriptor left a fixed array of COM interfaces out, so the record leaked them, and `y.a := x.a` stored references nobody had
counted: clearing the source freed the object under the copy. Such a field is one member with its length now, in records and classes.
Test test_record_with_an_array_of_interfaces.
