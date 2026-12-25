---
summary: "Rev<T>(a) in the body of Rev2<T> was an unknown type T"
type: bug
prio: 70
track: P
---

# Rev<T>(a) in the body of Rev2<T> was an unknown type T

**Status: fixed 2026-12-25 (dupwt).** CollectGenMethodSpecs follows the uses through the bodies of the generic
methods of the class until nothing new turns up.
