---
title: "C++17: a function template defined after a forward declaration lost the declaration's default template arguments"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. A namespace-scope function template that is declared and later defined is two templates, and CxoResolve lets only one of them compete (the definition, so its body can be instantiated). That one had no defaults when only the declaration gave them, so a defaulted parameter could not be deduced. llvm bit.h's `template <typename T, typename = enable_if_t<is_unsigned_v<T>>> T rotr (T, int);` defined as `template <typename T, typename> T rotr (T V, int R)` had no viable function for llvm::rotr<uint64_t> (x, 49) (Hashing.h:263, APInt.cpp and FoldingSet.cpp, both compile now). The competing template now takes the defaults only the other gives ([temp.param]/12), type and value parameters alike (CxoMergeTDefaults). Test test/cpp17/default_template_argument_from_a_forward_declaration.cpp."
---
