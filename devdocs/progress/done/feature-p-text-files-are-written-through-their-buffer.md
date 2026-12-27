---
summary: "WriteLn(f, x) made two system calls"
type: bug
prio: 35
track: P
---

# WriteLn(f, x) made two system calls

**Status: fixed 2026-12-27 (dupwt).** 500000 lines: 3.8 s before, 1.1 s now, 0.27 s with fpc. As in fpc, a file that is not closed or flushed loses its last block. A redirected Output is written at each line end, as an unhandled exception runs no finalization here (bug-p-an-unhandled-exception-runs-no-finalization).
