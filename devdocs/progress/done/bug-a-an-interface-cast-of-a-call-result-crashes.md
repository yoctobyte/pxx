---
summary: "(List.Get(0) as IFoo).Id crashed"
type: bug
prio: 60
track: A
---

# (List.Get(0) as IFoo).Id crashed

**Status: fixed 2026-12-24 (dupwt).** A call that returns an interface lowers to the address of its temp, and the cast stored that as the instance. A failed interface cast raises EInvalidCast now, where it ended the program silently. Test: test/test_interface_cast_of_a_call_result.pas.
