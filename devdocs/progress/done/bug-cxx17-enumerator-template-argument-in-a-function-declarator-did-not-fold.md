---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: std::array<uint32_t, HASH_LENGTH / 4> as a parameter or return type (HASH_LENGTH an enumerator) made an array instance whose size() was 0; llvm SHA1/SHA256 asserted (HashBuilderTest 72 crashes)
---

# An enumerator template argument in a function declarator did not fold

A template argument in a function declarator is folded while the
declarator is parsed, before sema binds its names. An enumerator there
(`std::array<uint32_t, HASH_LENGTH / 4>`, HASH_LENGTH an unnamed-enum
member, or a namespace-scope enumerator) did not resolve: CxeTemplateName
looks names up only in evaluation scopes, and none was set. The fold failed
and the type took an instance whose bound `_Nm` was 0. Its key, folded
later, still mangled as Lm5E. A caller's `std::array<unsigned, 5>` was a
different type ("no viable function"), and in llvm's SHA1::final,
`HashResult[i]` asserted `__n < size ()`. That is every SHA1/SHA256 case of
SupportTests HashBuilderTest (72 crashes). A `static constexpr int` worked;
only enumerators failed.

Fix:
- compiler/cxx_template.inc CxtFoldArg records the scope of the
  argument's top node (CtNScope) in CxtArgNodeScope while it evaluates.
- compiler/cxx_constexpr.inc CxeTemplateName looks an unresolved
  unqualified name up there, and in the node's own CtNScope, last.

HashBuilderTest: 108/108 with SHA1.cpp and SHA256.cpp rebuilt (was 36).

Test: test/cpp17/enumerator_template_argument_in_a_function_declarator_folds.
The published compiler prints sizes of 0.
