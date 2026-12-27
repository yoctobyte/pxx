---
summary: "{$if} looked in every unit loaded so far: a wrong branch, silently"
type: bug
prio: 50
track: P
---

# {$if} looked in every unit loaded so far: a wrong branch, silently

**Status: fixed 2026-12-27 (dupwt).** A unit compiled after another saw that one's constants, types and names, private ones too, before those of the units it names itself. Now: the file, the interfaces of the units it names (the last one first), then the names of System, which declared() did not know. A value two units away is still found, last.
