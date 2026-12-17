---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: std::vector<int> v{{1, 2, 3}} took the initializer-list constructor with one int from three values; {{7}} emitted a braced scalar C rejects
---

# Nested braces of several values made one scalar element

`std::vector<std::uint8_t> bytes = {{0xCA, 0xFE, 0xBA, 0xBE}}` and
`std::vector<int> v{{1, 2, 3}}`: phase one of [over.match.list] asks
whether every element converts to E. `{1, 2, 3}` cannot convert to a
scalar, so the initializer-list constructor is not viable there, and phase
two passes the inner braces as the argument (four elements, as g++).
CxoListIcs0 checked nested braced elements against a class E only, so it
built `(unsigned char [1]){{202, 254, 186, 190}}` and the C stage said
"expected C expression". Reported by pxx2 (nlohmann
unit-byte_container_with_subtype).

`{{7}}` and `{{}}`, which do take the initializer-list constructor (one
element), put the braced scalar into the C backing array, `(int [1]){{7}}`.
pxx's C stage rejects that too. This was broken before the change.

Fix:
- compiler/cxx_overload.inc CxoListIcs0: a nested list of more than one
  value makes the constructor not viable for a scalar E (builtin, pointer,
  enum).
- compiler/cxx_sema.inc CxsMakeInitList: a braced element of a scalar E
  becomes the value it holds, or a zero for `{}`.

Test: test/cpp17/nested_braces_of_several_values_are_the_list_not_one_scalar_element.
