---
track: C
type: bug
prio: 60
status: done
found: 2026-12-23
found-by: the regression runs on seven (run 17)
summary: "With pin v456 an x86-64 C program including crtl's math.h did not compile: __builtin_isinf_sign and __builtin_nanf are newer."
---

# crtl's math.h needs builtins the pin lacks

The long double isinf and isfinite macros (0fa8e8924a) and NAN (2747ff5a8a) use
builtins added in the same commits. Both are under __has_builtin now, with the
older definitions for a compiler without them. The five cmath lib-test jobs
that run the pin (lround, integral_family, constants, nan_payload,
no_pascal_hijack) are the test. A new pin makes the guards unnecessary.
