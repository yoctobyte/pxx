---
summary: "C: an undeclared name that begins with two underscores, used as a value, is 0 without a message (`f = __foo;`); gcc refuses it"
type: bug
prio: 45
track: C
status: done
---
# An undeclared reserved name is 0

A recorded choice in ParseCPrimary (the `__`-names are our gap, not the program's mistake), but silent. Make it an
error, run the C corpora, gcc's and the kernel's headers, and keep a list of what still needs the zero.

## Done 2027-01-02

An error everywhere, constants and static initialisers included (those were a warning and a null slot for other names
too). Test: `c_undeclared_reserved_names_refused`. What it uncovered: `bug-c-predefined-limits-and-dates-were-zero`.
