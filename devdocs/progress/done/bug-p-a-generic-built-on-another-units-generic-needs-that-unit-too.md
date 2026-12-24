---
summary: "a unit's generic built on another unit's generic needed that other unit in the program's uses clause"
type: bug
prio: 50
track: P
---

# a unit's generic built on another unit's generic needed that other unit in the program's uses clause

**Status: fixed 2026-12-24 (dupwt).** `uses Generics.Collections` alone: generic template IComparer not found. A
declaration the compiler writes itself may now name any template.

Tests: test_generics_collections_no_leak, test_generics_collections_alone.
