---
slug: bug-cpp17-out-of-line-members-and-ctor-templates-of-class-templates
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B, on std::cout << 42's path through libstdc++. Six fixes. Out-of-line member template definitions (basic_ostream::_M_insert) now attach to the in-class template. Out-of-line members whose return type is typename C<T>::name (char_traits::copy, basic_string::copy) now match their in-class declaration. In-class default arguments survive an out-of-line definition. Constructor templates of class template instances are now candidates and are partially ordered (basic_string(const char*)). New e2e row cpp17/class_template_members matches g++."
status: done
---

# Out-of-line members and constructor templates of class templates

These blockers came one after another on `std::cout << 42`'s path. Each has a small repro, and all are in the new row.

- **An out-of-line member template definition was a separate function.** `template<class C> template<class V> Os<C>& Os<C>::ins(V) {...}` created a new non-template `ins` beside the in-class member template. Instantiation then found "no definition". Now `CpDeclare` attaches it to the member template's pattern (cxx_parse_decl).
- **A `typename C<T>::name` return type didn't match.** Example: `typename char_traits<_CharT>::char_type*`, or basic_string's `size_type`, whose typedef is `_Alloc_traits::size_type`. Written out of line, it never matched the in-class type, so the definition became a second overload: "no definition", or "ambiguous". Now `CpSameRedeclType` resolves typedef members of the class template, through typedef chains, on both sides (`CpOwnMemberType`).
- **Default arguments were lost.** Merging the definition replaced the in-class parameter scope, dropping defaults such as `basic_string::copy`'s `__pos = 0`. They now carry over (`CpCarryDefaults`).
- **Constructor templates of instances were never candidates.** An instance's member template is a clone whose pattern is a template. So `CxsHasUserCtor` and `CxsCtorSet` (cxx_sema) missed the constructor flag, and `CxoResolve` took the constructor for a member function needing an object. Now `CxsTmplFunc` follows the clone to the function, and so does `CxoResolve`.
- **Partial ordering read the clone's template type.** It now uses `CxtFuncPatternType`. `template<class = A> bs(const C*, const A& = A())` now beats `template<class T> explicit bs(const T&, const A& = A())`, as g++ chooses.

The parser and sema edits are in frank-user's files and were announced to them.

## Test

New row `cpp17/class_template_members` in the cxx17 end-to-end loop, output equal to g++. It covers:
- `Os<C>::ins` defined out of line;
- `tr<C>::cp` with a `typename tr<C>::ct*` return;
- `bs<C, A>::cp` through a typedef chain, with a default from the class;
- constructor templates, in copy-init and direct-init;
- instance enumerators;
- `cn<true>`.

`std::cout << 42` now stops at basic_string.h:1186 ("the called expression is not a function"), and `std::string s = p` at basic_string.h:246 (`_M_local_buf` not declared).
