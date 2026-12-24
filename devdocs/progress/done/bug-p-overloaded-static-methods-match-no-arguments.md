---
summary: "Two overloads of a static method: no call matched"
type: bug
prio: 50
track: P
---

# Two overloads of a static method: no call matched

**Status: fixed 2026-12-24 (dupwt).** The overload probe took parameter 0 to be Self, which a `static` method has not. UMthFirstParam answers it in one place. Test: test/test_overloaded_static_methods.pas.
