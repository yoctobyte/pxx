# bug: `(P[k])[i]` over an array of pointers indexes the array

`P[k][i]` with `P: array[0..3] of PByte` is right since
bug-p-indexing-an-array-of-pointers-element-indexes-the-array (the arm in
pasparser_lval.inc's subscript chain). The parenthesised spelling goes
through the expression parser's postfix path instead, which does not
type the element through the array's pointee:

    (P[k])[i+1] := 22;   { FPC: one byte at P[k]+i+1; pxx: 8 bytes at P[k+i+1] }

Silent, and it writes past the array. Rare in real code. Repro and the
FPC output: test/test_p_array_of_pointers_element_index.pas has the
unparenthesised form; add `(P[k])[i+1]` there when this is fixed.

## Fixed 2026-12-23

pasparser_expr.inc, the grouped-value subscript arm: a pointer variable or an
array-of-pointers element in parentheses types its subscript through the
pointee. The row test_p_array_of_pointers_element_index covers `(P[k])[i]`.
