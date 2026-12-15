# bug: C++ `thread_local` / `__thread` lowered as a plain global

cmake's cmDebuggerPosixPipeConnection.cxx (through std::call_once in
<mutex>) would not link once libCMakeLib.a held pxx objects:

    _ZSt15__once_callable: TLS definition in libstdc++.so section .tbss
    mismatches non-TLS reference in libCMakeLib.a(cmDebuggerPosixPipeConnection.cxx.o)

The parser set cdfThreadLocal for `thread_local` and `__thread`, and
nothing read it. The C the front end wrote had no `__thread`, so every
thread shared one object, and libstdc++'s `extern __thread void*
__once_callable` was referenced as an ordinary variable.

Fix (cxx_emit.inc): CxgGlobal and CxgVarDecl note where CxgGlobals stood,
and for a thread-local variable CxgTlsMark puts `__thread` after the
`extern `/`static ` of each declaration they appended (the once-guard of a
block-scope one too, so it is per thread). A block-scope `thread_local` is
static ([basic.stc.thread]/1). The C stage already gives an object real ELF
TLS (GOTTPOFF / TPOFF32).

In a direct executable an `extern __thread` that nothing defines used to get
a slot in pxx's gs block, a different object from the library's (call_once
then called a null __once_call). It now stays an ordinary extern, so
CheckUndefinedExternData refuses it by name, as it did before
(cparser.inc CApplyThreadLocalStorage).

Test: cpp17/thread_local_is_per_thread_in_an_object (pxx -c, g++ links, a
second thread sees its own copies, call_once runs once).

Still open: [[feature-cxx17-thread-local-dynamic-init-per-thread]].
