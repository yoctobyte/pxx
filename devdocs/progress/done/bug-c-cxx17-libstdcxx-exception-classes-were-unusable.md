---
title: "--cxx17: libstdc++'s exception classes were unusable (extern \"C++\", late-used functions, key function)"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx2, fixed by claude-dupwt)

`std::bad_alloc b;`, `e.what()` on a `std::runtime_error`, and catching a
library exception all failed:

1. **`extern "C++"` was taken as `extern "C"`.** The parser skipped the
   linkage string and counted every linkage block as C. libstdc++'s
   `<bits/exception.h>` wraps `std::exception` in `extern "C++" { }`, so
   its members got unmangled names: `static void exception(...)` and
   `extern void ~exception(...)` (C error "stray token 'exception'").
   The runtime_error case failed at load with "undefined symbol: what".
2. **Functions used during emission were never defined.** The emitter
   walked the used functions once, after sema. A function first used while
   emitting, such as `std::exception()` from bad_alloc's implicit
   constructor, got a prototype but no body
   ("undefined symbol: _ZNSt9exceptionC1Ev").
3. **No key function rule.** Every polymorphic class got a private
   `static` vtable and type_info, library classes included. A
   `catch (const std::logic_error &)` compared against a private copy and
   could not match a `std::length_error` libstdc++ throws.

## Fix

1. CpParseDeclaration: `extern "C++"` sets the C-linkage depth to 0 for
   its block, `extern "C"` increments it, and both restore it afterwards.
2. Sema's worklist is drainable (CxsDrain). CxgEmit walks the worklist,
   draining it before each item, until nothing new turns up.
3. CxgVtExternal: when a class's key function (the first virtual
   function that is neither pure nor inline) has no body in this unit, its
   `_ZTV`/`_ZTI` are external references under the `stdc++.h` marker, so
   they bind to libstdc++.so.6.

## Test

test/cpp17/lib_exceptions.cpp is in the `--cxx17` Makefile row and equals
g++. It throws library exceptions, catches them as bases, derives from
std::runtime_error, and calls what() through library vtables.
