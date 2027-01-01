---
summary: in plain (Cfront-style) C++ mode `int fn(int);` inside a block is "expected C expression"
type: bug
prio: 20
track: C
status: open
---
A prototype in a block whose parameter has no name is read as a variable with an
initialiser in C++ files compiled without --cxx17. With --cxx17 and in C it is
right. Loud.
