---
summary: "i386 -O1 and up: internal error 'out of removal rows' on a large C function"
type: bug
prio: 50
track: C
status: done
---

# i386: a large C function is refused with "out of removal rows"

Fixed 2027-01-01, in v458 and since 3da1b72f23 (29 December). The table of bytes
to remove had room for some 1200 accesses of locals that live in registers; a
function just below the limit could write past its end. It is now sized by the
function. Found by csmith (seed 1270018, i386).
Test: c_i386_many_register_local_accesses.
