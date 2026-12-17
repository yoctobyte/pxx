---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: C stage — `*p` on a pointer to an array of unknown bound loaded a pointer from the array's bytes when the pointer was spelled through an unsized array typedef (local, global, field, cast) or returned by a function; llvm Chrono's formatv crashed
---

# A pointer to an unsized array, through a typedef or a return, loaded instead of decaying

`char (*p)[]` had a pointee shape: the declarator reads an unknown bound
as 1 (bug-c-a-pointer-to-an-unsized-array-is-a-pointer-to-its-element),
so `*p` is the array and decays to its address. The other spellings had
no shape, and `*p` loaded 8 bytes from the array and used them as a
pointer:

- `typedef char u[]; u *p;` as a local, a global, a struct field, a
  parameter or in a cast (`*(u *) x`);
- a function returning `char (*)[]` (`char (*f (void))[]`, the bound read
  as 0).

The C++ frontend spells a `const char (&)[]` this way (`typedef char
cxarr_N[]`, `cxarr_N *f (...)`). llvm Chrono.h's `return {D.count (),
detail::unit<Period>::value}` goes through std::pair's forwarding
constructor with `U2 = const char (&)[]`, so StringRef got the pointer
0x68 ("h") and unittests/Support Chrono.DurationFormat crashed in strlen.

Fix (compiler/cparser.inc): every one of those spellings records the
1-element pointee shape the plain declarator records. That is the type
parser's arm over an unsized typedef, the local and file-scope
declarator stamps, the struct field stamp, and the function-returns-
pointer-to-array declarator.

Test: test/c_a_pointer_through_an_unsized_array_typedef_or_a_return_decays
(x86-64 and i386). The published compiler gets 2 of its 12 cases right.
