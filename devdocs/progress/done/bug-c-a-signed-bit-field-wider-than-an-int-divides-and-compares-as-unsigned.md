---
prio: 60
type: bug
status: done
---
# C: `x.f / 7`, `x.f % 7` and `x.f < 0` on `long long f : 40` were unsigned

The read sign-extends in the unsigned storage type and kept that type as the
value's tag; -129 / 7 was 2635249153387078783. The value is now tagged signed
(also for a signed field of exactly 32 bits). Silent, old, in v457 too.
Test: test/c_signed_bit_fields_wider_than_an_int.c.
