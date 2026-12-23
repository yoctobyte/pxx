---
title: "C++17: a template argument the evaluator can not fold is silently 0"
status: done
priority: 90
area: cxx17-frontend
created: 2026-12-23
---

`I<f ()>::v` was 0 when f () did not fold, with no diagnostic; g++ takes only a
constant there. It hid the wrong constants of bug-cxx17-constant-evaluation-
lost-writes-through-references, and fmt's endless recursion before that.

Now an error: "the value of argument N of template `X` is not a constant pxx
can evaluate: why". CxtNoteUnfolded keeps the class instances made with such an
argument outside a probe; CxsCheckUnfolded, at the end of the analysis, tries
each once more and reports those that still do not fold. The C++17 rows give no
false alarm. Function and variable templates are checked the same way where
their body is instantiated. The other places that took a made-up value are
errors too: an enumerator (it took the previous one's plus 1), a bit-field's
width (1), alignas (nothing asked).

The evaluator learned what the known cases needed (cxx_constexpr.inc):

- closures: captures by value and by reference, `[this]`, `[*this]`, generic
  lambdas, a lambda as an argument;
- local arrays: elements read, written, of class type, of array type, array
  members a constructor fills;
- pointers into them and to locals: `*p++ = x`, `p - a`, `p != e`, `&x`;
- range-for over an array, a class with begin/end, a braced list;
- `constexpr Tab tab;` (no initializer: the default constructor);
- `this` of a temporary;
- a call returning a reference as the place it names (`a[2] = 9` of a
  std::array, `std::get<1> (t) = 40`), evaluated once; `(a < b ? a : b) = 5`;
- bit-field stores, cut to the width (they kept the whole value);
- a class template's default member initializers (`T n = 5` was read as 0);
- `(int) 1 << 31`. gcc's memmodel.h has `MEMMODEL_MAX = INTTYPE_MAXIMUM (int)`,
  which pxx gave 32774 instead of INT_MAX;
- floating locals, fields and elements (kept as double, float ones rounded).

An array is an object whose fields are its elements (field -2 - i); a pointer
is a tagged (binding, path) pair, like a reference value. Every store copies
the object, so an evaluation stops with an error after 20 million copied
fields, and an array of more than 4096 elements is not modelled.

Rows: a_lambda_in_a_constant_expression,
range_for_and_member_calls_in_a_template_argument,
local_arrays_and_pointers_in_constant_evaluation,
a_crc_table_built_in_constant_evaluation,
floating_values_in_constant_evaluation,
calls_that_return_references_in_constant_evaluation.

Left: feature-cxx17-library-calls-the-constant-evaluator-lacks.
