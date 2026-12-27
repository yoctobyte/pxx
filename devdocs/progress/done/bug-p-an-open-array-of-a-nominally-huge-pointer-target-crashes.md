---
summary: "v^ with v: ^array[0..MaxInt div 4 - 1] given to an open array copied 2 GB"
type: bug
prio: 70
track: P
---

# v^ with v: ^array[0..MaxInt div 4 - 1] given to an open array copied 2 GB

**Status: fixed 2026-12-27 (dupwt).** From 256 MB on the elements themselves are passed. zlib inflate of fpc works.
