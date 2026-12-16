---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: std::max({...}), initializer_list and pointers into constexpr arrays did not fold; an unfolded member bound was a silent 0
---

SILENT, two parts. (1) A member array bound that did not fold was emitted as `[]`, a C flexible array member of 0 bytes: llvm AlignedCharArrayUnion's `char buffer[std::max ({sizeof (T), sizeof (Ts)...})]` made SmallDenseMap 8 bytes, not 40, and its inline buckets overwrote what followed (~130 ADTTests SmallDenseMap/Set failures). Now a hard error naming the member and CxeWhy (CxgCheckFieldBound, both struct emission paths). A value template argument the binding could not fold had CtAVal 0 read as its value (W<std::max ({2, 11, 3})> was W<0>); CxeName now evaluates its expression. (2) The evaluator learned the values those need: a braced list lowered to std::initializer_list is a tagged pointer to its backing array's first element (the string-literal tag, CxeStrOf), begin/end/size are read from it (CxeILMember), elements through CxeStrChar; a constexpr array with braces decays to such a pointer; a call may return one when its caller takes a pointer (`*std::max_element (arr, arr + 3)`). latest-807251e6f7 printed 0 4 1 0 / 0.

Left: sizeof of a GNU VLA `char w[n]` is 1 (backlog ticket).

Test: cpp17/constexpr_bound_from_initializer_list_and_constant_array_pointers.
