---
slug: bug-c-a-name-index-rehash-made-a-declaration-shadow-itself
track: C
prio: 40
type: bug
status: done
owner: claude-dupwt
created: 2026-12-08
found-by: claude-dupwt (parsing libstdc++'s <map> with the C++17 frontend)
summary: "When CtNameIndex (compiler/cxx_ast.inc) grew the name hash, the rehash already filed the new declaration, and the insert that followed then found it and set CtDShadow[d] := d. Any later walk of that name's overloads looped forever: `void f(); void f() noexcept(true);` hung the parser. Now a declaration keeps the previous head of its chain across a rehash and never shadows itself."
---

# A name-index rehash made a declaration shadow itself

`CtNameIndex(d)` grows the hash before inserting when it is half full.
`CtNameRehash` refiles every declaration, `d` included (it is already
counted in `CtDN`), and the newest wins each slot. The insert then
probed, found `d` itself as "the previous declaration of this name", and
set `CtDShadow[d] := d`.

The redeclaration check in `CpDeclare` walks the shadow chain looking for
a declaration of the same type. With a self-loop and no match (a
redeclaration that differs by `noexcept`) it never ended. It showed up as
`<map>` hanging, because crtl's prelude declares `memset` and glibc then
redeclares it `noexcept(true)`.

Fix: when the hash grows, take the chain's head before rehashing and make
it `d`'s shadow afterwards; the probe skips `d` itself.

Test: test/cpp17/parse_cases.cpp, namespace c21 (row next to parse_basics).
