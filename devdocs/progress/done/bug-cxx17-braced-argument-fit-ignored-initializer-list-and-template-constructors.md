---
title: "C++17: a braced argument counted as fitting any class with an initializer_list constructor or a constructor template"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxoListFitsCtor decides whether a braced argument can initialize a class parameter. It gave up, and said 'fits', as soon as the class had an initializer_list constructor or any constructor template. llvm's xxHash64({(const char *) p, n}) was therefore ambiguous between the StringRef and ArrayRef<uint8_t> overloads (xxhash.cpp). An initializer_list<E> constructor now takes the list only when every element converts to E (otherwise the other constructors are tried, [over.match.list]); a constructor template without a pack only when its arity fits the list. Elements of unknown type, packs and variadic templates still count as fitting. Test test/cpp17/braced_argument_skips_constructors_that_cannot_take_it.cpp."
---
