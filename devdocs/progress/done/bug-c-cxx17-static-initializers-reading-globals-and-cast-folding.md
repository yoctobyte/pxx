---
title: "--cxx17: variable templates; explicit specializations' members; globals initialized from other globals read 0; C folded (double)3/(double)2 to 1"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09 by claude-dupwt, on the census's type_traits probe)

`std::is_integral_v<T>` stopped at "`is_integral_v` is a template, not a
value". Fixing that uncovered four more bugs on the same path, two of them
silent wrong code:

1. **Variable templates were not supported.** CxsName refused the name.
   CxtInstantiateFunc only knew static data members, so a specialization's
   initializer was never instantiated.
2. **An explicit specialization's members were never emitted.**
   CxsIsTemplated counted the `template <>` scope as a template, so
   `isi<int>::value` was an undefined symbol.
3. **A global initialized from another global read 0 (wrong code).**
   `int g = S::value;` was emitted as a C file-scope initializer that reads
   another global. That is not a C constant expression, and the C frontend
   folded it to 0 without a word. The emitter's "constant" test looked only
   at the top node (a cast or a unary passed, whatever was under it).
4. **The C frontend folded `((double)(3)) / ((double)(2))` to 1 (wrong code).**
   With no float literal in the group, the integer folder ran. Plain C
   `double d = 3 / 2;` went the other way: 1.5 instead of 1, because the
   float folder evaluated integer leaves in double. That one was there before
   the C++ frontend existed.

## Fix

1. Variable templates:
   - CxsName takes a template whose pattern is a variable, with template
     arguments, to its specialization (CxtSpecialize).
   - CxtInstantiateFunc instantiates a variable template specialization's
     initializer under the arguments.
2. CxsIsTemplated ignores a template scope that declares no parameters.
3. CxgGlobal:
   - an integral initializer the evaluator folds (CxeEval) is emitted as its
     value;
   - otherwise the whole initializer must be C-constant (CxgIsCConst:
     literals, operators, casts and conditionals over them, a function's or
     a global's address), or it runs in `cx_global_init`.
4. cparser.inc:
   - CConstFloatGroupAt counts a cast to float or double as a float leaf;
   - a float global whose initializer has no float leaf at all
     (CConstInitHasFloat) folds as integer arithmetic and converts.
   Mixed forms such as `1 / 2 + 0.5` still fold the integer part in double:
   that needs typed folding.

## Tests

- test/cpp17/variable_templates.cpp is in the `--cxx17` row and equals g++
  (master: "`scaled` is a template, not a value"). It covers is_integral_v-
  style and sizeof variable templates, a mutable one, one in a function
  template, `isi<int>::value`, and `int g = S::value + S::n;`.
- test/cglobal_double_init_casts.c is in the C global-initializer row (rc 42
  like gcc; master rc 1).
