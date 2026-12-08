---
slug: feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx
track: C
prio: 10
type: feature
status: backlog
owner: claude-dupwt
created: 2026-12-08
found-by: owner 2026-12-08 ("modern C++ seems an achievable goal ... gather fellow pxx sessions ... we don't strive perfection, just complete implementation")
summary: "Modern C++ (C++17) in pxx: a new typed frontend (parse -> AST -> semantic analysis -> C), compiling the system's libstdc++ 15 headers and linking libstdc++.so.6, exceptions on setjmp. Three sessions in parallel."
---

# C++17 on pxx: a typed frontend, the real libstdc++

## The goal behind it (owner, 2026-12-08)

"pxx building gcc from plain source would be both a milestone and a totally
license compliant" result. gcc is written in C++ and builds its own
libstdc++ from the same tree, which is why the real libstdc++ was chosen
over a hand-written STL. The final milestone is pxx compiling gcc from its
release tarball. gcc builds itself with -fno-exceptions -fno-rtti, so that
path needs the C++11/14 core, templates and the STL parts gcc uses, but
not the exception runtime.

The wider aim (owner, same day): an MIT-licensed bootstrap. The distro
ships only the kernel (Rainyday), pxx, and the userland pxx builds from
source (toybox/busybox: one multicall binary). Everything else, gcc
included, is built by pxx from plain source; no foreign binary seed.

## Owner decisions (2026-12-08)

| question | decision |
|---|---|
| frontend | NEW typed frontend: parse to an AST, resolve every name and type, emit C. The token passes in compiler/cxxfront.inc are retired once the new one passes their tests. |
| standard library | the real one: libstdc++ 15 headers (/usr/include/c++/15), linked against /usr/lib/x86_64-linux-gnu/libstdc++.so.6. No hand-written STL. |
| standard | C++17 |
| exceptions | setjmp-based: try blocks and scopes with destructors register at run time; a throw longjmps and runs destructors on the way |
| quality bar | complete, not perfect. Wrong code is a bug; a clear refusal of a rare corner is acceptable. |

## Consequences of linking libstdc++.so

- **Itanium C++ ABI is mandatory.** Out-of-line library symbols (std::cout,
  std::ios_base::Init, the explicit `extern template` instantiations of
  basic_string/basic_ostream...) are found by their mangled names; our
  objects must mangle exactly as g++ does, and lay out classes, vtables,
  virtual bases and type_info exactly as g++ does, or calls into the .so
  corrupt memory.
- **Exceptions at the boundary.** libstdc++.so reports errors through
  std::__throw_* (bad_alloc, out_of_range, length_error, ...). Our runtime
  defines those (default visibility, so they interpose the .so's) and turns
  them into our setjmp throws. Known imperfection: a throw that crosses
  frames INSIDE the .so skips their destructors. Accepted.
- **gcc compatibility in the frontend.** The headers test __GNUC__ and use
  gcc builtins: type traits (__is_same, __is_trivially_copyable,
  __is_constructible, __underlying_type, ...), __builtin_launder,
  __builtin_addressof, __builtin_is_constant_evaluated, __has_builtin,
  attributes, inline namespaces (std::__cxx11), extern templates. The census
  (workstream C) lists which ones each header needs.

## Architecture (new files; the old cxxfront.inc is untouched until retired)

    .cpp --(existing C preprocessor)--> tokens
         --> compiler/cxx_parse.inc     full C++17 grammar -> AST
         --> compiler/cxx_sema*.inc     scopes, lookup, types, classes,
                                         overloads, templates, constexpr
         --> compiler/cxx_emit.inc      C source (Itanium-mangled names)
         --> the existing C frontend --> object
    runtime: lib/cxxrt/                 exceptions, RTTI glue, __throw_*,
                                         new/delete, guards (or the .so's)

- One AST and type representation, owned by workstream A, defined first in
  compiler/cxx_ast.inc. Others plug into it; changes to it go through A.
- Selected by a flag (e.g. `--cxx17`) until it passes every test/cpp_*.cpp
  row, then it becomes the default and the old passes go.
- Emitting C keeps every pxx target (x86-64, aarch64, rv32, xtensa)
  for free; only the ABI rules above are x86-64-specific at first.

## Workstreams

**A -- claude-dupwt: the trunk.** AST and type representation; C++17 parser
(declarations, declarators, classes, namespaces, templates as syntax,
lambdas, attributes); scopes and name lookup (incl. ADL hooks); class
layout; C emission. First milestone: the existing test/cpp_*.cpp rows
pass through the new frontend.

**B -- pxx: ABI first, then templates and overloads.**
- Now (independent of the trunk): an Itanium mangler and the layout rules
  (class, vtable, virtual base, type_info) as a self-contained unit with
  its own tests against g++ (`nm` of g++ objects is the oracle).
- After the trunk lands: template instantiation (class/function/variadic,
  partial specialization, deduction, SFINAE), overload resolution and
  implicit conversions, constexpr evaluation.

**C -- pxx2: runtime and library bring-up.**
- Now: lib/cxxrt -- the setjmp exception runtime (throw by type, catch by
  type_info compatible with libstdc++'s, the destructor chain, rethrow,
  std::terminate), std::__throw_* interposers, operator new/delete, static
  init guards and atexit (reuse the .so's __cxa_guard_* / __cxa_atexit).
  Written in C, usable from the frontend's output.
- Now: the libstdc++ census -- run each C++17 standard header through the
  pxx preprocessor; list every builtin, attribute and extension it needs,
  header by header, as a ticket table. This orders B's and A's work.
- After the trunk: lambdas, move semantics, exception lowering in the
  emitter, and header-by-header bring-up (<type_traits>, <utility>,
  <memory>, <vector>, <string>, <iostream>, <map>, <unordered_map>,
  <algorithm>, <functional>, <optional>, <variant>, ...).

## Tests

test/cpp17/*.cpp: each prints its results; a row compares pxx against g++
(`-std=c++17`). Rows are added by whoever lands the feature. Milestones:
(1) old test/cpp_*.cpp via the new frontend, (2) a <vector>/<string>
program, (3) <iostream> hello world, (4) a C++17 program using lambdas,
move, variant and exceptions together. (5) pxx builds libstdc++ from gcc's
source tree; (6) pxx builds gcc itself from its release tarball (the
headline milestone).

## Coordination

- Floor protocol as now ("Taking the floor" / "Landed"), gate quick, one
  push at a time.
- Each workstream owns its files; cross-file changes are announced first.
- Each fix or feature: a done ticket under devdocs/progress/done/ plus a row.
