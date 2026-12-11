---
slug: bug-c-a-parenthesized-row-of-a-2d-struct-array-uses-the-slot-stride
title: "A parenthesized row of a 2-D struct array strides by 8 and loses its record"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: pxx (cc1plus ICE at cp/lex.cc:214 init_operators, ovl_op_info[2][N])
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. A partial index of a 2-D array (`q[a]`, decayed to a row pointer) sized a STRUCT element with TypeSlotSize (8) instead of RecSize, and the decayed-row binop carried no element record, so a further subscript `(q[a])[i].y` stepped wrong and read field offset 0. The C++ emitter writes every 2-D struct array access this way. The arm now uses RecSize(ElemRecName) and stamps the record on the binop (ASTSOffset), and ResolveNodeRec's AN_INDEX arm reads it from a binop base. Test test/c_paren_row_of_2d_struct_array.c (rc 42, gcc too). Still open: `(*(q+1))[1].y` (deref of pointer arithmetic on the array) reads `.x`; it is another path, not one the C++ emitter produces."
---
