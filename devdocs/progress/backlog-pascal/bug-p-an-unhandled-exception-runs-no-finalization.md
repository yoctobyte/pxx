---
summary: "raise with no handler exits 217 at once; Halt runs the finalizations and exit procedures first"
type: bug
prio: 30
track: P
---

exception_emit.inc ends with a raw exit on every target. Halt goes through the finalization runner (PXXExitProcess).
