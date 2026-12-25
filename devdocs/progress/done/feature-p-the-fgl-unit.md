---
summary: "lib/rtl had no fgl unit (TFPGList, TFPGObjectList, TFPGMap, ...)"
type: feature
prio: 50
track: P
---

# The fgl unit

**Status: done 2026-12-25 (dupwt).** lib/rtl/fgl.pas: TFPGList,
TFPGObjectList, TFPGInterfacedObjectList, TFPGMap, TFPGMapObject,
TFPGMapInterfacedObjectData and TFPGListEnumerator, with fpc's names, results
and errors. Our own code over dynamic arrays, not fpc's source. The untyped
Add/Insert/IndexOf of TFPSList and TFPSMap are left out.

Unlike fpc's, TFPGMapInterfacedObjectData lets go of the objects it held.

Classes and Types each declared a TDuplicates; Classes now takes Types' as in
fpc, so `Map.Duplicates := dupAccept` works with both units in use.
