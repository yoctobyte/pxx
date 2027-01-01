---
summary: "pylib's PyFnKey read the global PyClosSlotSig 23000 lines above its declaration: every Pascal program using base64 or the zstream unit was refused"
type: bug
prio: 90
track: N
status: done
---

`uses base64` (and the zstream unit) pull pylib into a Pascal program, where a
global has to be declared before it is used: "undefined variable -- it is a
global declared later (PyClosSlotSig)". On master since 5823a2b280
(2027-01-01), never in a pin. PyFnKey now asks a forward-declared function.

Rows that catch it: test_base64_streams, test_zstream_unit.
