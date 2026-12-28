---
summary: "An unhandled exception ran no finalization and no ExitProc"
type: bug
prio: 30
track: P
---

# An unhandled exception ran no finalization and no ExitProc

**Status: fixed 2026-12-28 (dupwt).** The report is followed by Halt(217) (PXXUnhandledExit), so finalization sections and ExitProc run, on every target but ESP.
