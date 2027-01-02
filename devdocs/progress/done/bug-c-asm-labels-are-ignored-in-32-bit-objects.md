---
summary: "C: with --emit-obj on i386, arm32, riscv32 and xtensa, an asm label on a function definition or an extern variable was ignored without a message"
type: bug
prio: 40
track: C
status: done
---
# Asm labels are ignored in 32-bit objects

Only the 64-bit object writer called ObjApplyAsmLabels. Calls of a labelled function were right already. Also in
v458. Test: `c_asm_labels_in_32_bit_objects`.
