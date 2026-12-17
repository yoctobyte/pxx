---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: using Base::f; naming a class template base through its injected class name took the primary template's (dependent) overloads; llvm TrailingObjectsTest's getTrailingObjects() had no viable function
---

# A using-declaration of a base template's member named the pattern

In `class C1 : TO<C1, short> { ... using TO::get; }`, `TO` is the
injected class name of the base, so it names TO<C1, short>. pxx resolved
it to the primary template. The using-declaration's target was then the
pattern's member, and CxsOverloadSet collected the pattern's dependent
overloads. Every call to `get ()` in C1 had no viable function, including
calls before the using in class order. Without the using, lookup through
the base found the instance's members. llvm TrailingObjectsTest:
`using TrailingObjects::getTrailingObjects;`, then
`llvm::copy (ShortArray, getTrailingObjects ())`.

Fix: compiler/cxx_sema.inc. CxsUsingInstTarget moves a class-scope
using's target from a class template's pattern to the same-named member
of the base that is an instance of it. CxsOverloadSet uses it.

Not fixed here: the general resolution of a base template's injected
class name inside the derived class (`template <class... Ty> using FS =
TO::FS<Ty...>;` gets the pattern too). That went to pxx.

Test: test/cpp17/using_declaration_of_a_base_template_member_names_the_instance.

Follow-up: the redirect applies only when exactly one base of the
using's class is an instance of the pattern. Taking the first of several
collapsed std::variant's _Build_FUNs overload set (a base per
alternative) and broke row variant_of_unrelated_empty_structs_assigns,
which the gate caught before the push.
