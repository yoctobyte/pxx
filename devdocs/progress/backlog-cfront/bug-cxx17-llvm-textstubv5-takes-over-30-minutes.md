# C++: llvm TextStubV5.cpp takes over 30 minutes

lib/TextAPI/TextStubV5.cpp does not finish within 1800 s (126 MB peak, so
no memory blow-up: a slow path or a loop). g++ compiles it in seconds.
Every other unit of the llvm IR/MC/Object/DebugInfo set compiles in
minutes at most.

Next step: run it under `perf top` or stop it with gdb a few times to see
where it spins; then cut the file down (it is mostly json::Object and
Expected<...> handling of TBD v5 files).
