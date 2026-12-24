---
summary: "A var or const parameter of a named fixed array type was a copy during the call"
type: bug
prio: 45
track: A
---

# A var or const parameter of a named fixed array type was a copy during the call

**Status: fixed 2026-12-24 (dupwt).** The caller passed the address of a temporary and copied it back afterwards, so
an alias of the argument (the global itself, a pointer, a nested call) saw the
old values until the call returned. The argument's own address is passed now,
through a direct call, a method and a procedural type.

By-value parameters had the opposite defect: an array of two or more dimensions
was not copied, so the callee wrote into the caller's array.

Tests: test_fixed_array_parameters_are_the_arguments_own,
test_fixed_array_parameters_nested_and_records,
test_fixed_array_values_strings_and_two_dimensions.

Left: `High(x[1])` where x is a parameter of an array of string[10] answers from
the length, not 10.
