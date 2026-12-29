---
summary: "`cexp(1)` and a bool parameter called through a function pointer got the argument as it was"
type: bug
prio: 60
track: C
---

# `cexp(1)` and a bool parameter called through a function pointer got the argument as it was

**Status: done 2026-12-29 (dupwt).** The arguments of every call are converted now by CConvertArgs, through a function pointer as well. Before, a real or a complex of another width passed its own bytes for a _Complex parameter.
