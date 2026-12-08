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

## Open

- The frontend: emit the lowering, the program's type_info objects
  (`__class_type_info`, `__si_class_type_info`, `__vmi_class_type_info`
  vtables + 16) and per-type destructor thunks. Locals a handler reads after
  the try body changed them must be `volatile`.
- A throw crossing frames inside libstdc++.so skips their destructors
  (accepted in the plan).
- -fno-exceptions builds (gcc itself) need none of this but `operator new`
  and the `__throw_*` interposers, which then print and abort.
