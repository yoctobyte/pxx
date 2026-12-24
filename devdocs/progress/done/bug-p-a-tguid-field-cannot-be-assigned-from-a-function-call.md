---
summary: "`g.D1 := F` was refused as storing a call's result in a procedural slot"
type: bug
prio: 45
track: P
---

# `g.D1 := F` was refused as storing a call's result in a procedural slot

**Status: fixed 2026-12-24 (dupwt).** TGuid and TMethod are registered before any type is parsed, so their fields recorded procedural signature 0 for none. test_guid_field_assigned_from_a_call.
