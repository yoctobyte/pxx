---
title: "C++17: an initializer_list's backing array elements were never destroyed"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "A non-static backing array was emitted as a C compound literal of bitwise copies of frame temporaries (`(A[2]){(ctor(&t0), t0), ...}`), and neither the temporaries nor the copies got a destructor call. Every std::vector<std::string> v { \"a\", \"b\" }, and every call taking a braced list of class objects, leaked them. CxsMakeInitList now marks a backing array that ends with its full-expression ('ila'). CxgTempListArray builds each element in place in a frame array and registers each one as a full-expression temporary, so it is destroyed once, in reverse order. Lists an initializer_list variable or a range-for keeps are not marked, so they are not destroyed early. They still leak: backlog bug-cxx17-lifetime-extended-initializer-list-arrays-leak."
---

Test: test/cpp17/initializer_list_backing_array_elements_are_destroyed.cpp
(g++ and pxx: `call 36 live=0 ... after nested live=2 range-for 6 strings 2
40`). Frozen latest-eac1e59b9b ended with 18 objects still alive.

Found by the leak noted in bug-cxx17-guarded-static-local-temporaries-destroyed-every-call.
That note said the static case; the leak was general.
