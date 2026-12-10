---
title: "C++17: delete of a class object that converts to a pointer"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: delete of a class object that converts to a pointer

gcc tree-vect-loop.cc:3667 `delete first_loop_vinfo;` failed with "delete of a
non-pointer". first_loop_vinfo is an opt_loop_vec_info, an opt_pointer_wrapper
whose `operator T ()` gives the pointer. [expr.delete]/1 allows a class operand
with a single conversion function to a pointer.

Fix: cnkDelete in CxsExpr converts a class operand through its conversion
function (CxsConvFn) when that returns a pointer.

Test: cpp17/delete_through_conversion_function (fails on the old compiler).
