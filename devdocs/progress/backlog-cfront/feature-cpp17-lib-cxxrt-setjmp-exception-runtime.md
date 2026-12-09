---
slug: feature-cpp17-lib-cxxrt-setjmp-exception-runtime
track: C
prio: 10
type: feature
status: in-progress
owner: pxx2
created: 2026-12-08
parent: feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx
tags: [cxx, exceptions, runtime, libstdcxx]
summary: "lib/cxxrt: C++ exceptions on setjmp/longjmp for the C++17 frontend (workstream C). The runtime and its lowering contract are written and pass a g++-compared row; what remains is the frontend emitting the lowering, and the items under Open."
---

# lib/cxxrt: the setjmp C++ exception runtime

## What exists (2026-12-08)

- `lib/cxxrt/pxx_cxxrt.h`: the API and, in its header comment, the exact
  lowering the frontend emits for try/catch/throw/rethrow and for a local
  with a destructor.
- `lib/cxxrt/pxx_cxxrt.c`: the runtime. Included INTO the program, not in
  crtl: its `std::__throw_*` and `operator new`/`delete` must be the
  program's own definitions, so the executable exports them and
  libstdc++.so.6 calls them.
  - try frames and destructor registrations are per-thread stacks; a throw
    runs the destructors registered since the nearest try and longjmps to it;
  - a handler matches through the catch type's `type_info::__do_catch`
    (vtable slot 4), libstdc++'s own test, so base classes, pointers and
    qualification behave as in g++, for library and program classes;
  - begin/end catch, rethrow, a throw out of a handler (destroys the
    abandoned exception), a throw from a destructor during unwinding
    (terminate), `std::uncaught_exceptions()`;
  - terminate prints libstdc++'s text (`terminate called after throwing an
    instance of 'T'` and `what():` for an std::exception);
  - all 21 `std::__throw_*` libstdc++ exports, building the library's own
    exception objects through its constructors and vtables;
  - `operator new`/`new[]`/`delete`/`delete[]` (plain, sized, nothrow), with
    the new-handler loop and std::bad_alloc.
- `lib/cxxrt/stdc++.h`: the libstdc++ names used, declared from the Itanium
  ABI and `nm -D`; the file name binds them to libstdc++.so.6.
- noexcept (pxx_cxx_noexcept_violation, lowering in pxx_cxxrt.h) and
  std::terminate interposed, so it reports this runtime's exception. Row
  c_cxxrtterm26: six ways to terminate, stderr and status as g++'s.
- ios_base::failure, system_error, future_error and regex_error (row
  c_cxxrtmore26, against g++): system_error and future_error have no
  exported constructor, so they are built as their inline constructors
  build them. Their error_category must be std::_V2's (C++11 ABI).
- std::exception_ptr: current_exception, rethrow_exception, the
  out-of-line members, and a reference count in the record (an exception
  outlives its handler while an exception_ptr holds it). The __cxa_ entry
  points a compiled `throw` uses (__cxa_allocate_exception, _init_primary,
  _throw, _rethrow, _free) are ours too, so make_exception_ptr and the
  library's own direct throws (filesystem_error) reach this runtime -- the
  latter not yet exercised by a row. Row c_cxxrteptr26, against g++;
  valgrind: no leak.
- Threads: the state is `_Thread_local`; row c_cxxrtthr26 has four threads
  throw, rethrow and unwind 80,000 times at once, against g++ (pxx builds
  it with --threadsafe, as any <pthread.h> program).
- Row c_cxxrt26: test/c_cxxrt_basic.c, eight scenarios lowered by hand,
  against g++'s build of test/cxx/cxxrt_basic.cpp. It also matches when gcc
  builds the C.

Fixed on the way: a subscript of a dereferenced pointer cast (vtable
calls), copy relocations (type_info and vtable imports), .dynsym exports
(interposition), and malloc returning NULL (bug-c-malloc-ends-the-program-
instead-of-returning-null).

## The frontend lowering (2026-12-09)

compiler/cxx_eh.inc lowers --cxx17 onto this runtime, which
CxgEhAddRuntime puts in front of the emitted C (preprocessed alone with
PXX_CXXRT_FREESTANDING: no libc header, so nothing clashes):

- every local with a destructor (class arrays too) is registered when
  constructed and popped at scope exit; try/catch is a setjmp frame and a
  catch_match chain; throw builds the object in place; `throw;` rethrows;
- return leaves every try body and handler of the function, break and
  continue those entered under the current CxgLoopId;
- noexcept (plain, `(true)`, `throw()`) enters a guard frame with no
  setjmp: an escaping throw terminates there, before any destructor runs,
  as g++ does; noexcept(false) and other noexcept(expr) are not guarded;
- type_info: classes are the trunk's (Itanium key-function rule for
  library classes), enums and pointers ours, fundamentals libstdc++'s;
- -fno-exceptions turns all of it off.

Locals changed in a try body and read in its handler need no `volatile`:
pxx keeps them in memory across setjmp, at -O2 as well (eh_more checks it).

Rows, each equal to g++: cx17_eh_basics, cx17_eh_more, cx17_eh_noexcept
(including the terminating run: stderr and exit status), cx17_eh_lib.

## Open

- A throw crossing frames inside libstdc++.so skips their destructors
  (accepted in the plan).
- noexcept(expr) (ctfNoexceptExpr): guard it once sema evaluates the
  expression.
- Implicitly noexcept destructors are not guarded (a throwing destructor
  outside an unwind propagates instead of terminating).
- -fno-exceptions builds (gcc itself) prepend no runtime: operator new and
  the __throw_* functions are libstdc++'s own, so a library error there is
  a real C++ throw that nothing catches (terminate, as with g++
  -fno-exceptions). Check this at the gcc milestone.
