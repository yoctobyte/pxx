---
slug: bug-c-a-row-of-a-2d-pointer-array-loses-the-pointee-record
title: "((p)[a])[i]->f on a 2-D array of struct pointers reads every field at offset 0"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: pxx2 (cc1 bulk compare: -O0 `movq (%rax),%rax; movq 8(%rax),%rdx` in poll.c/threads.c/ifaddrs.c/signal.c)
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. The sibling of bug-c-a-parenthesized-row-of-a-2d-struct-array-uses-the-slot-stride for POINTER elements: an index over a decayed row (`(part)[a]`, a binop) took its record from the binop's ASTSOffset, which only a struct-element row carries, so `->field` on a struct-pointer element resolved no record and read offset 0. pxx's C++ emitter writes every 2-D access this way. In cc1, ix86_split_long_move's REG_P (part[0][0]) on `rtx part[2][4]` was false, so a 16-byte load split in the order that overwrote its own address register (wrong code). ResolveNodeRec's AN_INDEX arm now falls back to the array's PtrElemRec for a pointer-element row. Found by relinking cc1 with a g++-built i386-expand.o. Test test/c_row_of_2d_pointer_array_field.c (rc 42, gcc too)."
---
