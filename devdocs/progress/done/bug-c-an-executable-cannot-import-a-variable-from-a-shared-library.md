---
slug: bug-c-an-executable-cannot-import-a-variable-from-a-shared-library
track: C
prio: 12
type: bug
status: done
owner: pxx2
created: 2026-12-08
found-by: pxx2, prototyping lib/cxxrt (feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx)
tags: [cfront, elf, dynamic-linking, copy-relocation, cxx]
summary: "A C program that uses an extern VARIABLE defined only in a shared library (libstdc++.so.6's _ZTISt9exception type_info, a vtable, std::cout) is refused: 'undefined reference to extern variable ... An executable has no import for it to bind to'. Functions import through the GOT; data has no route. gcc's non-PIE answer is a copy relocation: the executable reserves st_size bytes in .bss, exports the symbol, and ld.so copies the library's initial value there (R_X86_64_COPY), after which the library binds to the program's copy. The C++ frontend needs it for every type_info, vtable and stream object of the library."
---

# An executable cannot import a variable from a shared library

## Measured 2026-12-08

    extern char _ZTISt9exception[];   /* typeinfo for std::exception, libstdc++.so.6 */
    ... use it ...

pxx: `error: undefined reference to extern variable `_ZTISt9exception' ...
it is declared `extern' and used, and nothing defines it. An executable has
no import for it to bind to, so it would read zero.`

The refusal is right for what pxx can do today (reading zero would be
worse). gcc links the same file: `nm` shows `_ZTISt9exception` as `V`/`B`
in the executable with a `R_X86_64_COPY` in .rela.dyn.

## Why it matters

The C++17 plan links libstdc++.so.6. Every `catch (const std::exception&)`
names `typeinfo for std::exception`; every class deriving from a library
class has a vtable whose type_info points at the library's; `std::cout`,
`std::cerr`, `std::string::npos`-style statics, `__cxxabiv1` vtables used
in the program's own type_info objects (`_ZTVN10__cxxabiv117__class_type_infoE`)
-- all data in the .so. Plain C needs it too (`environ`, `stdout` when a
program uses glibc's stdio through --system-libs, `optarg`).

## Plan (x86-64 executables)

1. Where the refusal fires: if the program is dynamic (or would be) and a
   library the program reaches (its DT_NEEDED set; header binding the way
   CHeaderLibraryFor does it for functions) exports the name as an OBJECT,
   read st_size from its .dynsym (extend elfdynsym.inc to return
   size/type), and allocate that many bytes in .bss, 16-aligned, as the
   variable's storage. Code generation is unchanged: it is a .bss object.
2. ELF writer: export the symbol in .dynsym (STT_OBJECT, GLOBAL, value =
   its .bss address, size = st_size) and add one `R_X86_64_COPY` (type 5)
   per such symbol to .rela.dyn (DT_RELASZ grows). The library's own
   references then resolve to the program's copy (interposition, same
   mechanism as bug-c-a-dynamic-executable-does-not-export-what-its-shared-
   libraries-reference).
3. Refuse, as today, when no reachable library defines it, and on targets
   whose writer has no COPY support yet (aarch64: R_AARCH64_COPY 1024 is the
   same shape; i386 R_386_COPY 5).

Test: the C prototype in /data/tmp/testtmp/cxxrt/tiproto.c (catch
matching through `type_info::__do_catch`, vtable slot 4, of
`_ZTISt9exception` against `_ZTISt12out_of_range`): g++ answers 1 1 0.

## Done 2026-12-08 (pxx2)

- Decided at the declaration (cparser.inc CTryCopyRelocImport, called from
  CRecordGlobalLinkage for a new `extern`): candidate libraries are the
  declaring header's (CHeaderLibraryFor), every library a function is
  already bound to, and libstdc++.so.6 for a C++ source -- never libc/libm,
  whose names crtl owns. elfdynsym.inc ElfSoObjectSize gives the library's
  st_size for an STT_OBJECT; the variable gets a fresh 16/32-aligned .bss
  block of that size before any code takes its address.
- A later DEFINITION in the program cancels it (CDropCopyRelocImport): the
  program's own value, as GNU ld does.
- elfwriter.inc: the library joins DT_NEEDED; the symbol is exported
  (GLOBAL OBJECT, st_size the library's) after the imports and exports; one
  R_X86_64_COPY each in .rela.dyn (DT_RELASZ grows); st_value and r_offset
  patched to the .bss address (PatchDynamicExports). ExeNeedsDynamic makes
  a program that imports only variables dynamic too.
- Row c_copyrel26 (test/c_copyreloc_import.c): typeinfo for std::exception,
  logic_error, runtime_error and out_of_range imported, catch matched through
  type_info::__do_catch: 1 1 0 1 as g++; the type_info's name read through
  the copy. Matches gcc's build.

Still open: aarch64 (R_AARCH64_COPY) and i386 (R_386_COPY) executables;
exporting the program's DATA definitions that a library names (only
functions are, see bug-c-a-dynamic-executable-does-not-export-...).
