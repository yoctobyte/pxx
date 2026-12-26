---
summary: "message with a text and DispatchStr were refused"
type: bug
prio: 30
track: P
---

# message with a text and DispatchStr were refused

**Status: fixed 2026-12-25 (dupwt).** The texts stand in the class block before its words; their (distance, code) pairs follow a (0, nil) pair, so PXXDispatch and the pinned compiler see the old layout. An override of DefaultHandlerStr is not called.
