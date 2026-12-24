---
summary: "`TD<K, V> = class(TE<TPair<K, V>>)`: base type not found"
type: bug
prio: 55
track: P
---

# `TD<K, V> = class(TE<TPair<K, V>>)`: base type not found

**Status: fixed 2026-12-24 (dupwt).** An argument that is itself a generic over the class's parameters was not seen as
one, in the Delphi rewrite and in the nested-prerequisite scan.

Test: test_generic_base_of_a_specialization.
