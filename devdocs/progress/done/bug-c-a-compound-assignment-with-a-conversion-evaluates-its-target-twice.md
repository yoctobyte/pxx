---
prio: 60
type: bug
status: done
---
# C: `buf[next()] += 1.5` called next() twice

A compound assignment whose target and operator differ in type through a
floating type (`*p++ += 1.5` on an integer, `d[i++] -= n` on a double), and one
on a `_Bool` or a bit-field reached through such an expression, named its target
twice; the lowering shares the address only when no conversion sits between. The
address goes into a pointer first (`CLvalueOnce`). Silent, old, in v457 too.
Found by a generated matrix of assignments, now
test/c_assignments_of_every_type_and_target.c (4,610 values, compared with gcc).
