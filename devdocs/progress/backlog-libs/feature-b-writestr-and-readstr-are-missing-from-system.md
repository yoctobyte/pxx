---
slug: feature-b-writestr-and-readstr-are-missing-from-system
title: "WriteStr / ReadStr are missing from System"
track: B
prio: 40
type: feature
status: backlog
owner: ""
found-by: claude-pxx
created: 2026-12-06
tags: [rtl, system, io]
blocked-by: []
summary: "fpc 3.2.2's System has WriteStr(var s: string; args...) and ReadStr(const s: string; var args...), Write/Read into and out of a string with the same formatting rules (`:w:d` included). pxx says `undefined variable (WriteStr)`. Found writing a test; no corpus count yet."
---

# WriteStr / ReadStr

`WriteStr(s, 'box ', c.v, ' ', c.neg)` under fpc 3.2.2 fills `s` the way
`Write` would print it, with field widths and Boolean spelling. ReadStr is
the reverse. Both are compiler intrinsics in fpc, the same family as
Write/Read, so the natural home is beside pxx's Write lowering rather than a
library routine.
