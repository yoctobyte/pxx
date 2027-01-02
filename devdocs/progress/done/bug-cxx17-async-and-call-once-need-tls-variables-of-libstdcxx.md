---
prio: 40
status: done
---
# C++: `std::async` and `std::call_once` need thread-local variables from libstdc++

They read `std::__once_callable` and `std::__once_call`, which libstdc++.so
defines as TLS symbols. pxx does not import a TLS variable from a shared
library (R_X86_64_TPOFF64 / DTPMOD64 against an undefined symbol), so
`#include <future>` programs that call `std::async`, or use a `std::promise`,
do not link.

Found 2026-12-29 while probing batch 233; `std::thread`, mutexes and condition
variables are not affected.

## Fixed 2027-01-02 (C++ lane)

`-c` objects linked by g++ already worked (pxx emits R_X86_64_GOTTPOFF
there). What failed was pxx's own executable link: an `extern __thread`
that no declaration defines was refused by CheckUndefinedExternData.

Now CApplyThreadLocalStorage asks the DT_NEEDED candidates (the copy-
relocation search, CTryCopyRelocImport0 with tls) for an STT_TLS symbol of
that name. If one defines it, the variable gets an 8-byte .bss slot, an
undefined GLOBAL TLS .dynsym entry and an R_X86_64_TPOFF64 relocation on
the slot. It is marked SymElfTls, so the access goes through
EmitElfTlsAddr, whose executable form is `mov rax, [slot]; add rax,
fs:[0]` (initial-exec). A later definition in the unit drops the import.

Test: test/cpp17/call_once_and_async_reach_libstdcxx_thread_locals.cpp
(call_once from 4 threads, async launch::async and deferred, promise set
from a thread, packaged_task), in CXX17_ROW; = g++.
