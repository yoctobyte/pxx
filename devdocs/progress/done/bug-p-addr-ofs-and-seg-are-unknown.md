---
summary: "Addr(x), Ofs(x) and Seg(x) were undefined variables; {$mode tp} needed @ for a procedure value and had long strings"
type: bug
prio: 45
track: P
---

# Addr(x), Ofs(x) and Seg(x) were undefined variables; {$mode tp} needed @ for a procedure value and had long strings

**Status: fixed 2026-12-25 (dupwt).** Addr reads as @. ModeReadsAsDelphi is the one answer for delphi, delphiunicode and tp, for the include pass as well.
