---
summary: "the units Generics.Defaults and Generics.Collections"
type: bug
prio: 40
track: B
---

# the units Generics.Defaults and Generics.Collections

**Status: fixed 2026-12-24 (dupwt).** Own code (Zlib): TList, TObjectList, TQueue, TObjectQueue, TStack, TObjectStack,
TDictionary, TObjectDictionary, THashSet, TPair, the comparers and equality
comparers. Exceptions, messages and notification order are those of fpc 3.2.2, checked
by running the same programs against both. A dictionary enumerates in the order of
addition, not fpc's hash order. Not included: sorted and tree collections, TThreadList,
Ptr enumerators.

Tests: test_generics_defaults and the four test_generics_collections programs.
