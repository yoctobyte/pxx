---
slug: bug-cxx17-reference-binding-sliced-through-conversion-function
title: "A reference to a class bound from an unrelated class sliced a copy instead of calling its conversion function"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. CxsConvert's reference branch converted an unrelated class source to the referenced class by value and bound that temporary; it never tried the source's conversion function. For gcc's value_range (operator const vrange &) that copied the abstract base vrange, so gimple_infer_range::range() (return m_ranges[i]) returned an object whose vtable held only __cxa_pure_virtual. pxx-built cc1 aborted in evrp at -O2 on any pointer walk (while (n-- > 0) s += *p++;), found by compiling pxx's own C tests with it (14 of the first 40 crashed). Now a non-explicit conversion function to the referenced class (CxsConvFnTo) is called and its result bound. Test test/cpp17/reference_to_class_binds_conversion_function_result.cpp (g++ and new: 2 2313 23, old: pure virtual method called)."
---
