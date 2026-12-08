---
slug: bug-c-a-dynamic-executable-does-not-export-what-its-shared-libraries-reference
track: C
prio: 15
type: bug
status: done
owner: pxx2
created: 2026-12-08
found-by: pxx2, workstream C of feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx
tags: [cfront, elf, dynamic-linking, interposition, cxx]
summary: "An executable pxx links against a shared library does not put its own definitions in .dynsym, so a library that references the same name (std::__throw_out_of_range_fmt in libstdc++.so.6) binds to its own copy, not the program's. GNU ld exports an executable's definition whenever a DT_NEEDED library references it; gcc's build of the same C file is interposed, pxx's aborts."
---

# A dynamic executable does not export what its shared libraries reference

## Measured 2026-12-08

A C program that defines `_ZSt24__throw_out_of_range_fmtPKcz`
(std::__throw_out_of_range_fmt) and calls the out-of-line
`std::string::at` in libstdc++.so.6 past the end. Its prototype for `at`
sits in a header named `stdc++.h`, so pxx's header-to-library binding
(CHeaderLibraryFor) gives the binary DT_NEEDED libstdc++.so.6, and it
links and runs:

- gcc (GNU ld): `readelf --dyn-syms` lists the program's
  `_ZSt24__throw_out_of_range_fmtPKcz`; libstdc++'s internal call
  resolves to it; prints "interposed: basic_string::at: ...".
- pxx: the symbol is not in .dynsym; libstdc++ calls its own copy, which
  throws a C++ exception; "terminate called after throwing an instance of
  'std::out_of_range'", SIGABRT.

## Why it matters

The C++17 plan's runtime (lib/cxxrt) turns errors raised inside
libstdc++.so into its setjmp throws by defining std::__throw_* in the
program. The same mechanism serves any C program that overrides a library
callback by name (malloc replacements seen by a .so, `__wrap`-free hooks).

## Fix

When the ELF writer builds a dynamic executable, for each DT_NEEDED
library read its .dynsym (pxx already reads it for the export check in
CHeaderLibraryFor) and add to the executable's .dynsym every GLOBAL/WEAK
symbol the program DEFINES whose name the library references as
undefined (or also defines: GNU ld exports then too, which is what makes
interposition work). Default visibility only; a `static` or
hidden-visibility definition stays local.

## Also seen

- There is no `-l<name>` for a C program: a prototype gets a library only
  from its header's name (CHeaderLibraryFor) or the Pascal `uses` door.
  `-lstdc++` is "IGNORED"/"unknown option" depending on position. The C++
  frontend's emitted C will need its externs bound to libstdc++.so.6; a
  gcc-style `-l` that binds otherwise-unresolved externs by the listed
  libraries' .dynsym would serve both.

## Done 2026-12-08 (pxx2)

- elfwriter.inc PlanDynamicExports: for each DT_NEEDED library (resolved
  through ld.so.cache), every program definition whose name the library's
  .dynsym mentions, defined or imported (elfdynsym.inc ElfSoNamesSymbol),
  is appended to the executable's .dynsym after the imports (their RELA
  indices unchanged), GLOBAL FUNC (WEAK for a weak definition), st_value
  patched to the code address; the one-bucket hash chain covers them.
- Only the program's own definitions: crtl's bodies (ProcObjRuntimeCopy),
  the Pascal runtime units (ProcUnitIdx), static, inline-only and
  non-default-visibility definitions and `main` are never exported, so
  libstdc++'s calls into glibc never land on crtl's different-ABI libc.
- dce.inc roots the same set (PlanDynamicExportsForDce): the interposer is
  called only by the library, and the pass had dropped its body.
- Row c_dynexp26 (test/c_dynexport_interposes.c): matches gcc's build;
  the compiler before the fix aborts in std::terminate.

Still open, not part of this fix: a gcc-style `-l<name>` for C programs
(see "Also seen" above). The C++ emitter will need its externs bound to
libstdc++.so.6; a header named after the library does it today.
