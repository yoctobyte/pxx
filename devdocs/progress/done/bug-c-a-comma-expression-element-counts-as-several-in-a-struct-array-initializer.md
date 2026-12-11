---
slug: bug-c-a-comma-expression-element-counts-as-several-in-a-struct-array-initializer
title: "A comma expression in a struct array initializer counts as several elements and oversizes the array"
track: C
prio: 95
type: bug
status: done
created: 2026-12-11
found-by: frank-user (cut down from a pxx-built cc1)
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. CBraceTopLevelInitCountAt tracked brace depth only, so a comma inside parentheses split an element: `struct P a[2] = { (mk (&t0, v), t0), (mk (&t2, w), t2) }` counted 8, and a block-scope struct array takes the larger of the declared size and the count, so sizeof (a) was 16, not 4 (the values were right). gcc's insn-modes.cc, lowered from C++ by cxx_emit, fills each poly_uint16 table from such an array with a byte loop to sizeof (cxarr): 1040 bytes into the 260-byte mode_size zeroed mode_precision and mode_nunits, and a pxx-built cc1 crashed on every input (division by zero, empty-aggregate errors, sizeof segfaults). Commas now count only outside parentheses. Test test/c_comma_expr_struct_array_init_count.c (rc 42, gcc too)."
---
