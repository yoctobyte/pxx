---
slug: bug-c-sizeof-and-declarators-over-pointers-to-arrays-that-are-refused
track: C
prio: 15
type: bug
status: backlog
created: 2026-12-30
summary: forms over pointers to arrays that are refused
---

# C: forms over pointers to arrays that are refused

Refused with a syntax error, never wrong code:

- `int (**(*f)(void))[4] = g;`
- `sizeof (*fp)()[1]`
- `sizeof (((int (*)[4])v))[1]`

Three pointer levels above an array (`rowp **r`) have their own error.
