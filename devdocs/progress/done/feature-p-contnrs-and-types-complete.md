---
summary: "Contnrs had no TObjectList; Types had no PtInRect, TRect.Union, TPointF"
type: feature
prio: 50
track: P
---

# Contnrs and Types are complete

**Status: fixed 2026-12-25 (dupwt).** Contnrs: TFPObjectList, TObjectList, TComponentList, TClassList, TOrderedList,
TStack, TQueue, TObjectStack, TObjectQueue, TFPHashList, TFPHashObjectList,
the three hash tables and the bucket lists. Classes: TList has Destroy,
AddList, Expand and Assign with an operator, and notifies non-nil items.
Types: the methods and operators of TPoint, TSize and TRect, TPointF, TRectF,
the Rect functions and the dynamic array names. Not in Types: the COM
constants and interfaces, the X11 names, TBitConverter.
fpc's TRectF.Union takes the smaller right and bottom edge; ours the larger.
