---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a static local std::initializer_list direct-list-initialized (`static ... const keys{ ... };`) kept a frame backing array that dangled from the second call
---

[dcl.init.list]/6: the backing array has the initializer_list's storage
duration. CxsInit chose a static array (CxsListStatic) only for
copy-initialization (st 0/1); `keys{ ... }` is st 3, so the array was a
block-scope compound literal memcpy'd into the static under its guard.
cmake's cmQtAutoGenInitializer::GetQtVersion iterated garbage
string_views on its second call: bad_alloc in all 24 Qt5Autogen tests
(pxx2's silist repro).

A variable (cdkVar) of static storage whose type is the initializer_list now
gets the static array however it
is initialized; member initializers (st 2/3 on a field) are unchanged.

Test: cpp17/static_initializer_list_direct_initialized_in_a_function_keeps_a_static_backing_array.
