---
summary: "C: after `{ static int n; ... }` an outer n still read the inner static"
type: bug
prio: 70
track: C
status: done
---
# A static in an inner block outlives the block

The brace unhooked locals and enumerators but not the block's statics, which are globals here.
CUnhookSyms takes those CNoteBlockStatics noted as well. Silent, in every release.
Test: `c_block_statics_end_with_their_block`.
