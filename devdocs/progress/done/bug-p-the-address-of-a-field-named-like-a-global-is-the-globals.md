---
summary: "@Output[i] and WriteLn(ErrOutput) took the standard file, not the field"
type: bug
prio: 60
track: P
---

# @Output[i] and WriteLn(ErrOutput) took the standard file, not the field

**Status: fixed 2026-12-25 (dupwt).** Both looked the name up without OwnFieldBeatsSym.
