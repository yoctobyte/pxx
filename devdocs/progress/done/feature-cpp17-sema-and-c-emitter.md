---
title: "C++17 frontend: semantic analysis and the C emitter (--cxx17)"
status: done
owner: claude-dupwt
track: C
area: c
---

## What (2026-12-09, claude-dupwt, workstream A)

`--cxx17` runs a C++ source through the new typed frontend end to end:
CxxParse17 (cxx_parse*.inc) -> CxsAnalyze (cxx_sema.inc) -> CxgEmit
(cxx_emit.inc), which writes C text for the C frontend.

Sema (cxx_sema.inc) rewrites the AST in place:
- It types every expression and does lookup: block point of declaration,
  class scope, then the lexical scope of an out-of-line member.
- Overload resolution goes through B's CxoResolve. Implicit conversions are
  cnkCast nodes (CtNIVal 6), and binding a reference is a cast to the
  reference type.
- It handles constructors and mem-initializers, default arguments,
  conversion functions (also behind builtin operators and conditions),
  `auto` and `auto *`, and the implicit copy constructor.
- A worklist analyses only what main-file code uses.

The emitter (cxx_emit.inc) builds on B's bridge (cxx_abi_bridge.inc):
- Class layout follows the Itanium ABI: packed C structs with every member
  at its offset, and bases stored as their data size.
- Calls use the mangled symbols. A function declared in a header links
  through `# 1 "file"` markers, so `stdc++.h` binds to libstdc++.so.6.
- Constructors are emitted as C2 bodies with C1 wrappers, destructors as
  D2 with D1; a D0 deleting destructor is added when a vtable names one.
- Polymorphism: Itanium type_info objects (class/si/vmi) and vtable groups,
  vptr stores in constructors and destructors, virtual calls through the
  slot (a qualified call stays direct), and this-adjusting thunks.
- Implicit default constructors, copy constructors and destructors are
  emitted when a class needs them.
- Locals are destroyed in reverse at block end and before
  return/break/continue.
- Arrays of class objects work element by element, including brace
  lists. `new[]`/`delete[]` use the Itanium array cookie.
- Dynamic initialization of globals runs in a constructor function.

cxx_eh.inc holds the exception hooks (stubs; workstream C fills them in).

## Test

Makefile row "the C++17 frontend end to end": cpp_static_namespace,
cpp_classes_basic, cpp_multiple_inheritance and cpp_object_arrays, compiled
with `--cxx17` against the libstdc++ 15 headers, give output equal to g++.

## Not yet

- Function and class template bodies (B's CxtInstantiateFunc is landing now).
- Returning a non-trivial class through a hidden return pointer, with NRVO.
- Passing a non-trivial class by invisible reference.
- Destroying temporaries at the end of the full expression. cpp_copy_ctor
  differs from g++ on exactly these three.
- Lambdas, range-for, exceptions.
