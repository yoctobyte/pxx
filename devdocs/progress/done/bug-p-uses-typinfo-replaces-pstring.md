---
prio: 55
type: bug
status: done
---
# Pascal: `uses TypInfo` replaced PString

TypInfo exported `PString = ^string[256]`, its internal layout for names. In a
program with `uses TypInfo`, `PString(@s)^` had the wrong length and text, and
could run out of memory. SysUtils carried a comment about it.

Fix: the type is called PRttiStr now (typinfo, resources, pyeval, the IDE demo).
Test: test_pstring_beside_typinfo.
