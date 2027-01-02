---
summary: "fgl: TFPSList made by itself (Create(ItemSize), Add, Insert, IndexOf, Remove, Extract, Assign, AddList, Sort, First, Last, List) was missing"
type: feature
prio: 30
track: P
status: done
---
# The untyped TFPSList

Our own code, compared with fpc 3.2.2; descendants may override CopyItem and Deref. Test: `test_untyped_fpslist`.
