---
summary: "TObject(x).Free skipped the destructor of a TInterfacedObject descendant"
type: bug
prio: 60
track: P
---

# TObject(x).Free skipped the destructor of a TInterfacedObject descendant

**Status: fixed 2026-12-24 (dupwt).** TInterfacedObject declared Destroy virtual, a new slot, so the root slot kept the empty default. It overrides now. Test: test/test_afterconstruction_and_beforedestruction.pas (class TJ).
