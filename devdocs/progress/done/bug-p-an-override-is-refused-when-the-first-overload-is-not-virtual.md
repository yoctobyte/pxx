---
summary: "cannot override: no virtual method found, for a method whose first overload in the ancestor is not virtual"
type: bug
prio: 60
track: P
---

# cannot override: no virtual method found, for a method whose first overload in the ancestor is not virtual

**Status: fixed 2026-12-25 (dupwt).** FindOverriddenSlot gave up when the lookup by name met a plain method. Found with fcl-passrc.
