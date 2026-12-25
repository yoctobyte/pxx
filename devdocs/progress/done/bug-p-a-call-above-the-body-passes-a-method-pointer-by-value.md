---
summary: "A call standing above the routine's body passed nil or @obj.Method by value and crashed"
type: bug
prio: 70
track: P
---

# A call above the body passed a method pointer (or nil for an interface) by value

**Status: fixed 2026-12-25 (dupwt).** A by-value record over 8 bytes, a method
pointer and an interface travel as the address of the caller's copy. The
parameter said so only once the BODY was parsed, so a call above it (forward
routines, methods, interface and abstract methods, and every nested routine)
handed over the value and the callee read through it: SIGSEGV. The header says
it now (ParamGoesByAddress), and the header-to-body matching ignores it
(ParamByRefDiffers).
