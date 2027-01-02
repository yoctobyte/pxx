---
summary: "C: in `enum { A = 1, B = 0x80000000 }` A stayed an int, so -1 < A was true; also the types of u'a', U strings and large literals on 32-bit targets"
type: bug
prio: 45
track: C
status: done
---
# An enumerator beside a big one is not the enum's type

Silent, also in v458. gcc gives every enumerator the enum's type once one of them does not fit an int. An enumerator of
2^63 or more made the enum signed. Also: `sizeof(u'a')` was 4 (gcc: 2), `U"ab"[0]` was signed, and on 32-bit targets
_Generic called a literal like 2147483648 `long`, where it is `long long`.
Tests: `c_enumerators_have_the_enums_type`, `c_types_of_literals`.
