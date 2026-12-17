---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: owner_all = owner_read | owner_write folded to 0 when an operator|(perms, perms) followed the enum; llvm create_directory got mode 000 (FileSystemTest, VFS tests)
---

# An enumerator in its own enum's body took the enum's type

Inside an enum's body an enumerator has the underlying type (int when
it isn't fixed), not the enum type ([dcl.enum]/5). Sema numbers
enumerators lazily, after the whole TU is parsed. It typed `owner_read`
in `owner_all = owner_read | owner_write | owner_exe` as `perms`, so the
`|` bound to llvm's `operator|(perms, perms)`, which is declared after the
enum. That call isn't constexpr, so the initializer failed to fold and the
enumerator took 0. Every default `perms Perms = owner_all | group_all`
was then 0, and sys::fs::create_directory made directories with mode
000. The result was 39 SupportTests FileSystemTest failures, plus the
VirtualFileSystemTest ones that create temp dirs.

Fix: compiler/cxx_sema.inc. CxsEnumValues records the enum it is
numbering (CxsEnumBody, saved and restored). While it does, an enumerator
of that enum is typed as the fixed underlying type, else int.

FileSystemTest: 38/38 (with the constexpr-object fix).

Test: test/cpp17/enumerator_in_its_own_enum_body_has_the_underlying_type.
The published compiler prints 0 for owner_all.
