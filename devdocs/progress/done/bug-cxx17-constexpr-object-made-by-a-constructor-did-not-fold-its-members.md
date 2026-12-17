---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a constexpr object built by a user constructor read its fields as the constructor's argument by position (or 0), and obj.size() did not fold; llvm SmallString<DefaultReadChunkSize + Content.size()> was SmallString<0>
---

# A constexpr object made by a constructor did not fold its members

CxeMember read a field of a constexpr object as the argument in that
field's position, whether the object came from braces or from a
constructor. With a user constructor that read the wrong value:
`P(int x) : a(x * 2)` read `a` as x, and a field with no argument in its
position read 0. A field of a base was refused outright. A member function
call on such an object (`C.size ()`) failed to fold, since its body's
implicit `this->Length` had no object. llvm's
`constexpr StringLiteral Content = "0123456789"` (StringLiteral :
StringRef, `: StringRef (Str, N - 1)`) made
`SmallString<fs::DefaultReadChunkSize + Content.size ()>` a SmallString<0>
(FileSystemTest.readNativeFileToEOF).

Fix: compiler/cxx_constexpr.inc.
- CxeCtorField evaluates the field's mem-initializer with the
  constructor's parameters bound, and falls back to the default member
  initializer. A base's field goes through the mem-initializer that
  constructs that base (CxeHasAncestor), recursively.
- CxeCall runs a non-static member function on a constexpr object with
  CxeThisVar set to it, and CxeObjectVar resolves `this` to it.

Not covered: a field set only by a `= default` constructor
(`constexpr SR E;`).

Test: test/cpp17/constexpr_object_made_by_a_constructor_folds_its_members.
The published compiler prints 0 1 0 0 / 5 0 0.
