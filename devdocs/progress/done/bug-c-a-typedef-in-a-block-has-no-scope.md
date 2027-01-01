---
summary: "C: a typedef in a block was the file's: refused when it shadowed one, silent when only an array length differed, and visible after the block"
type: bug
prio: 60
track: C
status: done
---
# A typedef in a block has no scope

A block's typedef gets its own row and takes the hash slot of the outer one; CTypedefLeaveBlock puts
it back. `typedef int Q[3]; f() { typedef int Q[5]; }` left Q five long for the rest of the file.
Test: `c_typedefs_have_block_scope`.
