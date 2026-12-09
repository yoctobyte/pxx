---
slug: bug-cpp17-spec-args-enumerators-and-static-const-initializers
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: wi::binary_traits<T1, T2> chose no partial specialization: enumerator names in specialization arguments and static const members initialized with enumerators did not fold
status: done
---

# Enumerators in specialization arguments

CxtChooseSpec folds the specializations' arguments with names looked up from the template's scope (CxtFoldScope), and a const variable's initializer is evaluated in its own scope. gcc wide-int.h operators (tree.cc etc.).

Row: cpp17/template_gcc_shapes.
