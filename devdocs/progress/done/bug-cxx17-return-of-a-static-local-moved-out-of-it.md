---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: return x; implicitly moved x whatever its storage; a static local (llvm vfs::getRealFileSystem's static IntrusiveRefCntPtr) was moved out of, so every later call returned null
---

# Return of a static local moved out of it

`return x;` with x a named non-reference variable of class type made x
an xvalue, so the return moved it. That holds only for an object of
automatic storage, a local or a parameter ([class.copy.elision]/3). A
static local, a namespace-scope variable or a static data member was
moved too. llvm's `IntrusiveRefCntPtr<FileSystem> vfs::getRealFileSystem
() { static IntrusiveRefCntPtr<FileSystem> FS (new RealFileSystem (true));
return FS; }` emptied FS on its first call (a static initializer's),
and every later call returned null. VirtualFileSystemTest's real-FS tests
and FileCollectorTest crashed on `FS->dir_begin`.

Fix: compiler/cxx_sema.inc. CxsAutomaticVar is true for a parameter,
or a block- or function-scope variable that is not static, extern or
thread_local. The return statement's implicit move requires it.

VirtualFileSystemTest + FileCollectorTest: 26/26 with the next fix (was 15).

Test: test/cpp17/return_of_a_static_or_global_copies_only_a_local_is_moved.
The published compiler crashes on it.
