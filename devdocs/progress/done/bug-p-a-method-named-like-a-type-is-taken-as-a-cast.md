---
summary: "a method named like a built-in type was taken as a cast when called unqualified"
type: bug
prio: 50
track: P
---

# a method named like a built-in type was taken as a cast when called unqualified

**Status: fixed 2026-12-24 (dupwt).** In a class with a method `Word`, `Word(x)` in another method compiled as the cast
and the method never ran, without a warning (found in lib/rtl/json.pas by
pxx-nilpy). A method now hides a type of the same name, as in fpc; `System.Byte(x)`
is still the cast.

Test: test_method_named_like_a_type.
