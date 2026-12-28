---
summary: "Read(a); Read(b) with the numbers on separate lines gave 0"
type: bug
prio: 75
track: P
---

# Read(a); Read(b) with the numbers on separate lines gave 0

**Status: fixed 2026-12-28 (dupwt).** Bare Read, ReadLn and Eof go through the Input of textfile on every target but ESP. ReadLn of a Double, Single or Currency was refused; a million lines take 1.2 s, was 6.7 s. A child process that inherits stdin no longer sees what the parent has buffered, as with fpc.
