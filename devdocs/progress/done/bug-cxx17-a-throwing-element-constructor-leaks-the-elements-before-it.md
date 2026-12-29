---
summary: "C++: a throwing element constructor left the elements before it undestroyed, and new[] its memory"
type: bug
prio: 55
track: C
---

# C++: a throwing element constructor left the elements before it undestroyed, and new[] its memory

**Status: done 2026-12-29 (dupwt).** A cleanup with a progress counter around the element loop (CxgArrPart). Members, bases, new T and temporaries: bug-cxx17-a-throwing-constructor-leaves-bases-members-and-temporaries-undestroyed.
