---
title: "C++17: `T (&x).f ()` at statement start parsed as a declaration"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: a functional cast of `&x` followed by a member call

gcc ipa-prop.cc:3312 and tree-ssa-math-opts.cc:6549:

```cpp
analysis_dom_walker (&fbi).walk (ENTRY_BLOCK_PTR_FOR_FN (cfun));
```

`CpStmtIsDecl` took `T (` followed by `*`, `&` or `&&` as a declaration
outright, so `.walk` gave "expected `;`". It now skips to the matching
`)` and decides by the next token, as it already did for `T (x)`. A
declarator continues with `;`, `=`, `,`, `(`, `[`, `{` or `)`; `.` or `->`
or an operator makes it an expression.

Test: `test/cpp17/paren_declarator_or_functional_cast.cpp` in the
`--cxx17` row.
