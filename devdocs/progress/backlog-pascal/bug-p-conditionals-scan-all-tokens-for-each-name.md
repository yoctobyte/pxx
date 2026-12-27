---
summary: "A unit with thousands of {$if} is slow: each name scans every token"
type: bug
prio: 20
track: P
---

matrix.pp of fpc rtl-extra takes 29 seconds. PasCondConstIntIn and PasCondTokText.
