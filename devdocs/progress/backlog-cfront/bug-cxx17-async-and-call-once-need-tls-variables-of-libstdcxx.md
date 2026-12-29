---
prio: 40
---
# C++: `std::async` and `std::call_once` need thread-local variables from libstdc++

They read `std::__once_callable` and `std::__once_call`, which libstdc++.so
defines as TLS symbols. pxx does not import a TLS variable from a shared
library (R_X86_64_TPOFF64 / DTPMOD64 against an undefined symbol), so
`#include <future>` programs that call `std::async`, or use a `std::promise`,
do not link.

Found 2026-12-29 while probing batch 233; `std::thread`, mutexes and condition
variables are not affected.
