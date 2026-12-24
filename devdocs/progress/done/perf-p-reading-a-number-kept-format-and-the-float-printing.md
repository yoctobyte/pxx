---
summary: "StrToInt and every list kept Format for their error messages"
type: perf
prio: 50
track: P
---

# StrToInt and every list kept Format for their error messages

The errors were raised with CreateFmt, so a program that reads a number or has
a list carried Format with the float printing, 20 to 30 KB. SysUtils and Classes build those
messages by concatenation now. x86-64 code: a TStringList with Add and Sort
80464 -> 48020 bytes; StrToInt alone is a 20133-byte program.
