---
summary: "F(s) with s: array of Single called the array of Double overload when that was declared first"
type: bug
prio: 75
track: P
---

# F(s) with s: array of Single called the array of Double overload when that was declared first

**Status: fixed 2026-12-24 (dupwt).** A dynamic array is never an exact match for an open array parameter, and the
level given instead did not look at the element type, so all candidates tied.
Short string and managed string arrays had the same tie.

With a single candidate of another element type the call compiled and read
garbage; it is now refused, as fpc does (numbers of another size or kind,
short against managed strings).

Tests: test_open_array_overload_by_element,
test_open_array_overload_short_and_managed_strings.
