---
summary: "The PUSH and POP directives did nothing: a packing or a check set between them went on to the end of the file"
type: bug
prio: 75
track: P
---

# The PUSH and POP directives did nothing: a packing or a check set between them went on to the end of the file

**Status: done 2026-12-28 (dupwt).** They were on the list of directives without effect. Now they save and restore the packing, the enumeration size, H, scoped enumerations, Q, R, I, C, nil checks and B. A POP without a PUSH is an error.
