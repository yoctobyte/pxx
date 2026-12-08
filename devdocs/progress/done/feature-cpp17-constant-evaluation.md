---
slug: feature-cpp17-constant-evaluation
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: compiler/cxx_constexpr.inc evaluates integral constant expressions, including calls of constexpr functions through a small interpreter. CxeEval(node, var v) is used for template arguments, array bounds and if constexpr. It agrees with g++ on 16 expressions and refuses overflow, division by zero and an out-of-range shift."
status: done
---

# Constant evaluation (cxx_constexpr.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).

`CxeEval(n, var v: Int64): Boolean` works on sema-typed nodes. Every result
is wrapped to the node type's width and signedness (LP64).

## Covered

- **Literals:** integer, character, boolean and `nullptr`.
- **Operators:**
  - unary `+ - ~ !`;
  - the binary arithmetic, bitwise, shift and comparison operators, with signedness taken from the converted operand types;
  - `&& ||` with short circuit;
  - `?:` and the comma operator.
- **Casts and size queries:**
  - casts to integral and enum types;
  - `sizeof` and `alignof` (classes from CtDIVal/CtDAlign, as layout fills them).
- **Names:**
  - enumerators;
  - constexpr variables, and const integral variables with constant initializers;
  - template value parameters bound by cxx_template.inc's context stack.
- **constexpr function calls:** interpreted, with parameters, defaults, local variables, assignment and compound assignment, `++`/`--`, `if`, `while`, `do`, `for`, `break`, `continue` and `return`. Recursion is bounded by depth and step limits.
- **Not constants:** signed overflow, division by zero and out-of-range shifts are refused, as [expr.const] requires.

## Test

Row `cxx_constexpr` (test-core):

- `test/cpp17/cxx_constexpr.pas` builds the expressions of `test/cpp17/cxx_constexpr_oracle.cpp` as sema would leave them.
- Its 16 values are diffed against what the g++-built oracle prints. They include recursive `fact`, `sumto` with a `for` loop, `fib` with `while (n--)`, and `K<7>::v` through a bound template parameter.
- The three refused cases are listed as `refused`.

## Not yet

- floating point;
- class-type (literal type) values, arrays and pointers in constant expressions;
- `switch` in constexpr functions;
- `__builtin_*` constant folding (the libstdc++ census will rank which ones).
