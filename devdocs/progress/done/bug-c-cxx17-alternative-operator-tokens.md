---
title: "C++17: the alternative tokens (and, or, not, bitand ...) were identifiers"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `and`, `or`, `not` and the rest

gcc analyzer/kf-lang-cp.cc:160 writes `cd.num_args () == 1 or
cd.num_args () == 2`: "expected `;` (at `or`)". The lexer now turns `and`,
`or`, `not`, `not_eq`, `bitand`, `bitor`, `xor`, `compl`, `and_eq`,
`or_eq` and `xor_eq` into their operators. This applies to the typed
frontend only (`--cxx17`, `--cxx17-ast`), because pre-standard code
through the Cfront path may use them as names.

Test: `test/cpp17/alternative_operator_tokens.cpp` in the `--cxx17` row.
