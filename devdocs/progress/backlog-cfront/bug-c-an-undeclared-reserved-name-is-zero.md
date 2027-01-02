---
summary: "C: an undeclared name that begins with two underscores, used as a value, is 0 without a message (`f = __foo;`); gcc refuses it"
type: bug
prio: 45
track: C
status: open
---
# An undeclared reserved name is 0

A recorded choice in ParseCPrimary (the `__`-names are our gap, not the program's mistake), but silent. Make it an
error, run the C corpora, gcc's and the kernel's headers, and keep a list of what still needs the zero.
