---
summary: "an override of TMemoryStream.Realloc, TComponent.DefineProperties or TCriticalSection.Acquire/Release is refused"
type: feature
prio: 25
track: P
---

fpc declares them virtual (SyncObjs through TSynchroObject). lib/rtl has no Realloc and no DefineProperties, and Acquire/Release are plain methods.

Done: TMemoryStream.Realloc and Capacity over TCustomMemoryStream, and Acquire/Release through TSynchroObject. TComponent.DefineProperties waits for TFiler, TReader and TWriter, which Classes does not have.
