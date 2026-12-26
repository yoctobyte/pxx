---
summary: "with p^ do begin p := Next, with a[i] do begin Inc(i) and with F do read another record or call F again, silently"
type: bug
prio: 90
track: P
---

# with p^ do begin p := Next, with a[i] do begin Inc(i) and with F do read another record or call F again, silently

**Status: fixed 2026-12-25 (dupwt).** WithOperandOnce takes the address of a place, or a copy of a call result, on entry. A plain variable and its fields stay direct. The release time of an interface operand may differ from fpc.
