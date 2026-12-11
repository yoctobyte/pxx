---
slug: bug-cxx17-const-ref-to-bit-field-passes-the-word-address
title: "A const reference bound to a bit-field took the address of the word holding it"
track: C++
prio: 95
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. CxgAddr emitted `&(obj.bitfield)` for a bit-field lvalue bound to a reference; pxx's C stage took that as the address of the containing word, so the callee read the neighbouring bits too. C++ binds a const reference to a bit-field through a temporary holding its value ([dcl.init.ref]); CxgAddr now does that for any field with a width (CtDTarget >= 0). Found in pxx-built gcc cc1: layout_type builds poly_int (TYPE_PRECISION (type)) through a `const unsigned &` constructor, and tree_type_common keeps the 16-bit mode in the same word, so the size read as mode | precision << 16, no integer mode fitted, and every integer type got VOIDmode (ICE in trunc_int_for_mode on `int main (void) { return 0; }`). Test test/cpp17/const_ref_to_bit_field_binds_a_temporary.cpp; old pxx printed 4194322 for 64."
---
