---
summary: "type TP = TDictionary<K, V> in a generic class: unknown type TEqualityComparisonFunc$Integer"
type: bug
prio: 65
track: P
---

# type TP = TDictionary<K, V> in a generic class: unknown type TEqualityComparisonFunc$Integer

**Status: fixed 2026-12-25 (dupwt).** Instances minted for the right-hand side were registered as nested types of
the class, but the method bodies of their templates stand in the unit.
