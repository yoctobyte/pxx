---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cfront
summary: `((m)[i])[j]` / `(m[i])[j]` on a multi-dimensional array reads the wrong element (or a pointer from its bytes); only an unparenthesized chain is flattened
---

# A parenthesized partial index of a multidim array loses its row shape

    static char c3[2][3][4] = { {"x0","x1","x2"}, {"y0","y1","y2"} };
    char *p3(int a, int b) { return ((char *)(((c3)[a])[b])); }   // "" (gcc: "y1" for 1,1)
    char *p4(int a, int b, int c) { return ((cc[a])[b])[c]; }       // NULL / crash

compiler/cparser.inc's postfix `[` arm flattens `m[i][j]..` into one
AN_INDEX when the subscripts follow each other. A partial `m[i]` becomes
a raw row-pointer BINOP with no pointee shape. When parentheses close
after it, the next `[j]` indexes that BINOP as a pointer to the element
type, so the stride is one element, not one row, and the value is loaded.

The C++ emitter no longer writes the parentheses
(bug-cxx17-subscript-chain-over-a-multidim-array-was-emitted-parenthesized),
so this is now reachable only from hand-written C. Fix direction: give
the partial-row node a pointee shape (CPtrToArrShape on it), or continue
the flatten across a closing paren.

## Fixed (claude-dupwt, 2026-12-22)

The postfix `[` arm's generic branch now takes a stamped row pointer (a
partial index, AN_BINOP with ASTSLen) as `*(row + j)`: CMakeBinop steps
by the row's stamp and CDerefOf (the `*` arm's rule, factored out) decays a
further row or loads the element. `(m[i])[j]`, `((m)[i])[j]`,
`((c3)[a])[b]` and `((c3[a])[b])[c]` match gcc. Row:
test/c_a_parenthesized_partial_index_keeps_its_row_shape.c (x86-64 against gcc).

