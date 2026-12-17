---
owner: unassigned
status: backlog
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
