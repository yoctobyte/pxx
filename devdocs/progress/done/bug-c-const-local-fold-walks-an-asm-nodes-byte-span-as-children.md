# bug: the constant-local fold walks an asm node's byte span as children

Found 2026-12-29 building Linux entirely by pxx (allpxx.sh): kbuild's
`cc -S scripts/mod/devicetable-offsets.c` (kcc.py compiles it with pxx's
kbuild-records.h, 217 inline-asm `.asciz` records in main) ran out of the
job's 16 GB on seven. One compile: 80 s, 16.9 GB, at every -O level.

CFoldConstLocals (cparser.inc) asks HasKind of each statement whether a
goto or label is under it, by Gather: every node of the subtree through
ASTLeft/ASTRight. An AN_ASM's ASTLeft and ASTRight are a byte offset and a
length in AsmBytes, not nodes. Once a function's asm bytes reached offsets
in the function's own node range, those numbers named real nodes, and the
walk visited shared subtrees over and over (gdb: Gather 29000 frames deep,
the same node twice in a row). With `.ascii` (one byte less per record) the
numbers missed, by luck.

## Fixed (2026-12-29)

Gather does not descend into an AN_ASM. devicetable-offsets.c: 1.1 s,
89 MB.

RefuseUnder (same procedure) also follows an AN_ASM's two numbers as
nodes, under a depth limit of 200; it only refuses folds, so it errs safe,
and it is left as it is.

Test: c_many_inline_asm_strings_in_one_function (220 asm strings in main
after 40 small functions; before the fix over 40 s and 8.5 GB, now about
2 s), in test-core with a 60 s timeout.
