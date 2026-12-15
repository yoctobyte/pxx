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
