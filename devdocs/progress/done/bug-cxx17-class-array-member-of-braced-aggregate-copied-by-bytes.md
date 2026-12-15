---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: an aggregate whose array member of class type came from a nested braced list (`struct A2 { std::string e[2]; }; A2 T = {{ "BOOL", "PATH" }};`, std::array<std::string, N>) was a C compound literal, its strings copied out by bytes; cmake/ctest/cpack aborted at exit (cmState.cxx cmCacheEntryTypes)
---

# Class-typed array member of a braced aggregate copied by bytes

pxx2 reported this from the all-pxx cmake run. `cmake --version` aborted
at exit with free(): invalid size, because cmState.cxx has
`static const std::array<std::string, 7> cmCacheEntryTypes = {{ "BOOL", ... }}`.

CxgListInPlace (cxx_emit.inc) decides whether a class list is built in
place. It looked only at the list's direct elements, and an array
member's nested list never qualified. The aggregate went through a
compound literal, and each std::string kept its short-string pointer
into the temporary.

A new CxgArrListInPlace says when an array list holds an element that
must be built in place. Nested arrays count too. CxgListInto now builds
such a member slot by slot with CxgArrListInto, which uses CxgInitInto
per element. Slots the list leaves out of a class array that needs a
constructor are default-constructed (CxgArrCtor). Global and local
variables, std::array, 2-D string arrays and arrays of aggregates all
match g++, valgrind-clean.

Test: cpp17/array_member_of_class_type_from_a_braced_list_builds_each_element_in_place.
