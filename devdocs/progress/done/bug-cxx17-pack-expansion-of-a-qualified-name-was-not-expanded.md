---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: Ms::Tag... (a member of each element of a type pack) stayed unexpanded; llvm PointerSumTypeTest overflowed the compiler's stack
---

# A pack expansion of a qualified name was not expanded

CxtSubstArgs expands a non-type pack expansion argument in two ways. The
`Ns...` case takes unqualified names only, and the `(K + I)...` case takes
anything but a name. `Ms::Tag...` (a qualified name whose qualifier is a
type pack) matched neither, so it stayed one unexpanded argument.

llvm's PointerSumTypeHelper computes
`Min<MemberTs::Tag...>::value` with a recursive member template and its
one-argument partial specialization. The specialization never matched. The
primary template asked for `Min<>` again and again until pascal26 overflowed
its stack (segfault on unittests/ADT/PointerSumTypeTest.cpp).

Fix: compiler/cxx_template.inc. The general case also takes a name that
has a qualifier.

Test: test/cpp17/pack_expansion_of_a_member_of_each_type_pack_element.
The published compiler crashes on it.

Not fixed: an element of `Ms::Tag...` passed to an `int...` pack mangles
with the enumerator's unnamed enum type (L?2E). That was handed to the ABI
lane.
