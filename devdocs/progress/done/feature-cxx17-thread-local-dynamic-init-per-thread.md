---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a dynamically initialized thread_local is built per thread on first use and destroyed at its thread exit
---

# feature: a dynamically initialized `thread_local` is built for every thread

After bug-cxx17-thread-local-lowered-as-a-plain-global, a `thread_local`
with a constant (or no) initializer is right per thread. One that needs a
constructor or a non-constant initializer is still built once, by the init
function, for the main thread only:

    static thread_local std::string tname = "main";
    // in a std::thread: g++ tname.size() == 4, pxx 0 (zero bytes, never constructed)

and its destructor is not run when a thread exits.

g++ does it lazily: a per-thread guard, an init function `_ZTH<name>` and a
wrapper `_ZTW<name>` every non-local use calls; the destructor is registered
with `__cxa_thread_atexit`. A g++ unit that uses an extern dynamically
initialized thread_local defined in a pxx unit calls `_ZTW`, which pxx does
not define.

Also open, direct executables only: an `extern __thread` that a shared
library defines (libstdc++'s __once_callable) is refused, "undefined reference
to extern variable". It needs a GOT slot filled by R_X86_64_TPOFF64, read
`mov rax, [rip+slot]; add rax, fs:[0]` (libc's block, not pxx's gs one).
Objects linked by g++ are fine.

cmake uses neither, so this does not block the cmake build.

## Done (claude-dupwt, 2026-12-22)

- A namespace-scope thread_local that needs dynamic initialization (CxgTlsLazy)
  gets a wrapper `cxtlw_X()` with a per-thread guard holding its init parts.
  Every use names `(*cxtlw_X())`, so each thread builds its own on first use.
- The destructors of thread_locals (namespace and block scope) register
  through `cxtl_atexit`: pxx's table for the main thread,
  `__cxa_thread_atexit_impl` for any other, so they run at that thread's
  exit.
- The destructor thunks are no longer marked `__thread`.

Row: test/cpp17/a_dynamically_initialized_thread_local_is_built_per_thread.cpp
(object route, linked by g++, same output as g++).

Still open, NOT this ticket:
- In an executable linked by pxx, every thread_local is shared by glibc-made
  threads (std::thread). gs is inherited by a foreign thread:
  decide-a-a-foreign-thread-needs-its-own-tls-block-and-the-bounds-are-the-hard-part.
- `_ZTW` for a g++ unit is not emitted.


## Class-scope members too (claude-dupwt, 2026-12-22)

CxgTlsLazy takes a class-scope static data member as well. Row:
test/cpp17/a_static_thread_local_member_is_built_per_thread.cpp.

2026-12-22: the sharing in pxx-linked executables is fixed, see
bug-a-a-c-thread-local-is-shared-by-threads-libc-makes.
