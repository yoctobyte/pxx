---
summary: "A class constructor was refused on every target but x86-64"
type: bug
prio: 55
track: P
---

# A class constructor was refused on every target but x86-64

**Status: fixed 2026-12-24 (dupwt).** It was declared with a hidden class reference that the start-up code never passed: call argument count mismatch elsewhere, and on x86-64 garbage in Self, so ClassName in it crashed. It is static now, as in fpc. Test: test/test_a_class_constructor_calls_class_methods.pas.
