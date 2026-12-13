---
title: "C++17: new T[n]{a, b} was not initialized element by element"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxsNew took an array new's braced list as one construction of the element class: llvm APFloat.cpp:4868 `new APFloat[2]{APFloat(semIEEEdouble), APFloat(semIEEEdouble)}` found no viable constructor. Scalars fell to a conversion of the whole list. CxgNewExpr ignored the list in any case. Now sema makes each item its element's copy-initialization (a construction for a class, a conversion or nested list for others), and CxgNewExpr allocates as the class path does (with the array cookie when the element has a destructor), initializes the items in order, and value-initializes the rest (zeroed when that zeroes, then the default constructors through cximpl_actor). A constant count the list fills skips the rest, so APFloat, which has no default constructor, needs none. APFloat.cpp now stops at :3636. Test test/cpp17/array_new_with_a_braced_list_initializes_each_element.cpp."
---
