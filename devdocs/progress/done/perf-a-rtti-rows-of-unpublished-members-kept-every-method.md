---
summary: "The RTTI rows of unpublished methods kept every method of a used class"
type: perf
prio: 50
track: A
---

# RTTI rows of unpublished methods kept every method of a used class

Every method and field got an RTTI row for typinfo's lookups by name, and a
method's row is a root for dead-code removal. A whole program without unit
typinfo (NilPy always has it, through pylib) gets rows for published members
only now.

`TStringList` with an Add and a Sort: code 107606 -> 80731 bytes, data
116560 -> 65696 bytes.
