---
title: "C++17: assigning, copying or zeroing an empty class overwrote the member sharing its byte"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

An empty class has no state, and as an empty base it shares its byte with the
next member: unique_ptr keeps tuple<P*, default_delete>, the deleter at
offset 0 on the pointer. The emitter assigned an empty class as a C struct
copy (and copy-constructed and value-init zeroed it the same way), so
`_M_deleter() = std::forward<D>(u._M_deleter())` in unique_ptr's move
assignment wrote the released pointer's low byte (0) over the new pointer.
gcc's cc1, built by pxx, crashed at startup (init_options_once ->
diagnostic_text_output_format::update_printer).

cxx_emit: for an empty class (CxrIsEmpty) cnkAssign evaluates the right side
only, CxgConstructInto copies and zeroes nothing.
Test: cpp17/empty_class_assign_keeps_overlapping_member.
