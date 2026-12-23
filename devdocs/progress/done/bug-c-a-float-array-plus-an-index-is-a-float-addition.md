---
prio: 90
type: bug
status: done
track: A
---

# C: `x + i` with a float array x was a float addition

Regression of 0fa8e8924a (2026-12-23): `*(x + i)` and `f (x + i)` crashed for a
`float` array and an int variable i. An array's node carries its element's
type, and the new rule "an integer meeting a float converts to float" took the
array for a float. `x[i]`, pointers, and double arrays were not affected.

The rule, and the `?:` conversion of 33678c5bd0 with the same assumption, now
leave operands that decay to a pointer alone. Also fixed, older: `(_Bool) a`
of a _Bool array was the address, not 1.

Found by a SIMD benchmark. Test: c_arrays_decay_for_every_element_type, every
place an array decays, for 12 element types.
