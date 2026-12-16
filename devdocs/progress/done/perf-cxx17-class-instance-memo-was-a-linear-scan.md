---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: the class template instance memo was scanned linearly on every instantiation request; llvm SmallVectorTest took 49 minutes
---

CxtInstantiateClass, CxtFindInstance and the member-template instance path
looked an existing instance up by walking every entry of CxtSpecTmpl/Key,
comparing key strings. A typed-test unit makes tens of thousands of
instances and asks for them millions of times (partial ordering under
overload resolution substitutes and re-instantiates constantly): a gdb
sampling profile had 13 of 14 samples in that loop. llvm
unittests/ADT/SmallVectorTest.cpp took 2959 s; DenseMapTest timed out at
1200 s.

The memo now has an open-addressing hash index (CxtSpecLookup,
CxtSpecAdd). The memo only grows, and an earlier entry stays first on its
probe path, so the lookup returns the entry the scan found. SmallVectorTest:
161 s, same object size and symbols.

Test: cpp17/class_template_instances_are_found_again_after_thousands_of_instantiations
(a guard on instance identity across several index resizes; it does not
time anything).
