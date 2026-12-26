---
summary: "an override of TMemoryStream.Realloc, TComponent.DefineProperties or TCriticalSection.Acquire/Release is refused"
type: feature
prio: 25
track: P
---

fpc declares them virtual (SyncObjs through TSynchroObject). lib/rtl has no Realloc and no DefineProperties, and Acquire/Release are plain methods.
