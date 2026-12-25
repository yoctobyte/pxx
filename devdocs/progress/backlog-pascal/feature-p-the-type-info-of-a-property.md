---
summary: "PPropInfo^.PropType, the PTypeInfo of a published property, is missing"
type: feature
prio: 55
track: P
---

# PPropInfo^.PropType, the PTypeInfo of a published property, is missing

fpc: Name and Kind per property (LongInt tkInteger, TC tkEnumeration, TNotifyEvent tkMethod, TDateTime tkFloat), and the pointer equals TypeInfo(T). Needs a slot per property that points to the header TypeInfo(T) makes (RegisterTypeInfoReq), written after EmitTypeInfoHeaders. PropType(PropInfo) gives the kind today.
