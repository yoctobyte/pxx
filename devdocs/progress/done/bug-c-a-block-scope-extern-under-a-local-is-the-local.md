---
summary: "C: `int f(int x) { { extern int x; x++; } }` changed the parameter, not the global"
type: bug
prio: 50
track: C
status: done
---
# A block-scope extern under a local is the local

The declaration was read and dropped, so the name went on meaning the local. The local now leaves its
hash chain until the block ends (CHideLocalForExtern).
Test: `c_block_scope_extern_under_a_local`.
