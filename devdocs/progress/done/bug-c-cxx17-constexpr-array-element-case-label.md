---
title: "C++17: an element of a constexpr array was not a constant (case label)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: constexpr array elements in constant expressions

gcc's attribs.cc failed in pxx's C backend with "expected ':'".
`attr_access::from_mode_char` has `case mode_chars[access_none]:`, where
`mode_chars` is a `static constexpr char[]` member. The constexpr evaluator
had no case for a subscript, so the emitter's fallback wrote the access
itself, `case (_ZN11attr_access10mode_charsE)[0]:`, which the C parser
cannot read as a case label.

Fix: CxeEval handles cnkIndex (CxeIndex). It looks through sema's implicit
decay cast to a variable declared constexpr whose initializer is a braced
list or a string literal, and evaluates the indexed element. An index past
the list but within the bound gives 0. A plain const array is refused, as
g++ refuses it ("was not declared constexpr").

Test: `test/cpp17/constexpr_array_case_label.cpp` (+ `.h`), `--cxx17` row.
