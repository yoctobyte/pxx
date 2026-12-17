---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: the C++ emitter wrote every subscript base in parentheses, `((m)[i])[j]`, which the C stage does not flatten; a partial index of a multi-dimensional array then read a pointer from its bytes (llvm raw_ostream::changeColor crashed)
---

# A subscript chain over a multi-dimensional array was emitted parenthesized

llvm Process.cpp: `static const char colorcodes[2][2][16][11]`,
`return colorcodes[bg ? 1 : 0][bold ? 1 : 0][code & 15];`, a char[11]
that decays to a pointer. The emitter wrote
`(((colorcodes)[a])[b])[c]`. The C stage flattens a chain `m[i][j]..`
over a multi-dimensional array only when it is unparenthesized. Inside
the parentheses `(m[i])` is a partial index, a row pointer with no row
shape, so the next subscript stepped by one char and the result was a
pointer read from the table's bytes. raw_ostreamTest.Colors and
WithColorTest.ColorMode crashed in strlen.

Fix: compiler/cxx_emit.inc. A subscript base whose emitted form is an
identifier followed only by subscripts (CxgIsPlainPostfix) is written
without parentheses, so the chain stays one chain.

The C-stage gap itself, `(m[i])[j]` in hand-written C, is
devdocs/progress/backlog-cfront/bug-c-a-parenthesized-partial-index-of-a-multidim-array-loses-its-row-shape.md.

Test: test/cpp17/subscript_chain_over_a_four_dimensional_char_table_decays.
The published compiler fails on it.
