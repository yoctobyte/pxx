---
title: "C++17: a cast value template argument counted as dependent; a still-dependent typename lost its cv in substitution"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: gcc input.cc, `equal` in hash_table::find_with_hash

gcc's `location_hash` is `int_hash<location_t, UNKNOWN_LOCATION, ...>`, and
`UNKNOWN_LOCATION` is `((location_t) 0)`. Two faults combined:

1. **`CxtClosedNode` refused every cast** (the node carries a type), so a
   type with such an argument counted as dependent. `hash_map<location_hash,
   V>`'s Traits stayed "dependent" in its instance. A cast to a builtin type
   over a closed operand is now closed.
2. **`CxtSubstType` dropped cv on a typename that stays dependent**
   (`CtTyDependent(a, name, r)` without `CtTCv[t]`). `hash_entry::equal
   (const hash_entry &, const Key &b)` took `Key &`, and the
   `const compare_type &` argument did not bind: "no viable function for a
   call to equal" at hash-table.h:998. The cv is now kept.

input.cc compiles (diagnostic-spec.cc too).

Test: `test/cpp17/cast_value_targ_and_dependent_cv.cpp` in the `--cxx17`
row.
