---
summary: "A bare class method call in a static method was refused"
type: bug
prio: 50
track: P
---

# A bare class method call in a static method was refused

**Status: fixed 2026-12-24 (dupwt).** Static methods have no Self; a bare P means TC.P there. With parameters it was worse: the first one was passed as the class. Test: test/test_a_static_method_calls_class_methods.pas (= fpc).
