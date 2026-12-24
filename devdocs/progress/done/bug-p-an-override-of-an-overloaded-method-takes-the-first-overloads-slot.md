---
summary: "an `override` of an overloaded method replaced the first overload instead of its own"
type: bug
prio: 70
track: P
---

# an `override` of an overloaded method replaced the first overload instead of its own

**Status: fixed 2026-12-24 (dupwt).** The virtual slot was looked up by name only. With `M(LongInt)` and `M(string)`
both virtual, a descendant's `M(string); override` took the slot of `M(LongInt)`:
`M('t')` ran the parent's method and `M(4)` ran the string method with an integer
(a crash). No diagnostic. The slot is now the one of the method with the same
parameters (FindOverriddenSlot).

Tests: test_override_of_an_overload_takes_its_own_slot,
test_override_of_an_overload_two_levels.
