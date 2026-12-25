---
summary: "TEncoding was missing; TStrings had no encoding overloads"
type: feature
prio: 50
track: P
---

# TEncoding was missing; TStrings had no encoding overloads

**Status: fixed 2026-12-25 (dupwt).** Bytes to and from UTF-8 strings for UTF-8, UTF-16 in both orders and ASCII;
ANSI, Default and SystemEncoding pass bytes through. No UTF7. A byte order
mark at the start of a loaded file names the encoding and no longer ends up
in the first line. IniFiles does not take an encoding yet.
