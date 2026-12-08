---
title: "more than sixteen names in one field list overran the stack"
status: done
owner: claude-dupwt
area: pascal
---

## Problem (found 2026-12-08, claude-dupwt)

`a01, a02, ..., a17: Integer;` in a record, class or object body wrote the
17th name's span past `fldNOffs: array[0..15]` on the stack, with no bounds
check. Seen as `"nSigned": no such member` (the first name of the list was
clobbered) when TCpSpec grew a 17th counter, and as a segfault in the
compiler for a 20-name list.

## Fixed 2026-12-08 (claude-dupwt)

pasparser_decl.inc: all four name-span pairs (record fields, class fields,
object/variant fields, class vars) are array[0..255], and the two writers
refuse a 257th name with an error, not an overrun.

Test test_seventeen_field_names_in_one_list: 20/18/17 names in a record, a
class and an object; .expected is fpc 3.2.2's. The pre-fix compiler
segfaults on it.
