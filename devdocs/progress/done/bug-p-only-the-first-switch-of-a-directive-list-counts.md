---
summary: "{$R-,I-} left I/O checks on, {$Q+,R+} left range checks off, {$I-,R-} was an include file"
type: bug
prio: 80
track: P
---

# {$R-,I-} left I/O checks on, {$Q+,R+} left range checks off, {$I-,R-} was an include file

**Status: fixed 2026-12-25 (dupwt).** Each switch of the list now gets its own turn. Reset(f, n) also raised under {$I-}, from inside the textfile unit.
