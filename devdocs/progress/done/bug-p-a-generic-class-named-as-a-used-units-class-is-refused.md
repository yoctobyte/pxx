---
summary: "A generic class named like a class of a used unit (TStack with contnrs, TPoint with types) failed with `unknown type: T` or errors in that unit's source"
type: bug
prio: 40
track: P
status: done
---
# A generic class named as a used unit's class is refused

The header `TStack.Push` was given to contnrs' TStack, because that one has a Push too. A method
body belongs to a class of its own unit, so only that is asked now. The scan that collects a
template's bodies ahead of the parser also took those of `types.TPoint` for a generic TPoint; it
compares the source file now.

Test: `test_generic_class_named_as_a_used_units_class`.
