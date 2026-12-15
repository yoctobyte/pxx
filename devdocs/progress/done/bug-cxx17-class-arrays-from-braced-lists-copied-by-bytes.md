---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: class arrays from braced lists were built in a temporary and copied by bytes, so std::string members pointed into the dead copy (cmake --version: free(): invalid size at exit)
---

# Class arrays from braced lists copied by bytes

Reported by pxx2 from the cmake link on be2d0a636a. `cmake --version`
aborted at exit with `free(): invalid size`, while destroying cmakemain.cxx's
`const cmDocumentationEntry cmDocumentationUsage[2] = {...}`.

## Cause

- **Namespace-scope array:** the initializer was built in a local
  `cxarr`, then copied byte by byte into the variable. std::string's
  short-string pointer still pointed into the dead local.
- **Local array:** each braced element was built in a temporary and
  assigned into its slot (CxgInitElem), with the same result.
- **Left-out elements:** in `E three[3] = { {...} };` the slots the list
  leaves out stayed zero bytes and were never default-constructed. Their
  destructors then freed garbage.
- **initializer_list arrays:** the backing-array builders (static, kept
  and temporary) skipped in-place construction for a braced element.

## Fix

- New CxgArrayInto builds each element in its slot (CxgInitInto) and
  default-constructs the left-out slots (CxgArrCtor).
- CxgInitElem tries CxgInitInto before it falls back to an assignment.
- The three initializer_list array builders let a braced element be built
  in place.

Test: test/cpp17/class_arrays_from_braced_lists_build_each_element_in_place.cpp
(matches g++ and is clean under valgrind; frozen latest-be2d0a636a aborts
with free(): invalid pointer).
