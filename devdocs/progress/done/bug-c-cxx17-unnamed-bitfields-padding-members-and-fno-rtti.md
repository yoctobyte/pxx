---
title: "C++17: unnamed bit-fields; aggregate init past layout padding; -fno-rtti"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: unnamed bit-fields, padding members, -fno-rtti

Reported by pxx2 from the gcc 15.2 source census (all 617 host .cc files
stopped at the first two). Test: `test/cpp17/unnamed_bitfields.cpp` in the
`--cxx17` row (compared with g++).

- **Unnamed bit-fields** (`int :32;` in glibc's `struct timex`, reached from
  `<sys/time.h>`/`<time.h>`) were "expected a declarator". The declarator is
  now named `cxpad<token>` and flagged `cdfAnonymous`. It keeps its place in
  the layout, but aggregate initialization skips it (`CxsIsAggMember`), as
  [dcl.init.aggr] says.
- **Wrong code:** a braced aggregate initializer of a class whose C struct
  holds padding members (the packed layout's `char cxpad0[2]` after an
  `int :0`, an unnamed bit-field) was emitted positionally, so
  `P p = {1, 2, 3}` stored 3 in the padding and left `c` as 0. A class's
  braced list is now emitted with designated initializers
  (`{.a = 1, .b = 2, .c = 3}`, `CxgInitElems`).
- `-fno-rtti` / `-frtti` were "unknown option". They are accepted (gcc
  builds with -fno-rtti). pxx emits type_info only for classes that use
  it, so the flag changes nothing yet.
