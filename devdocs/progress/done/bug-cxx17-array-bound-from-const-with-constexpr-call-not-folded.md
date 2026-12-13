---
title: "C++17: an array bound naming a const initialized by a constexpr call (std::size) did not fold"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. llvm CrashRecoveryContext.cpp's `static const unsigned NumSignals = std::size(Signals); static struct sigaction PrevActions[NumSignals];` came out `static struct sigaction PrevActions[];`. A function analysed first named it as an undeclared cxd<id>_, a C-stage error (Signals.cpp too). Three gaps. (1) CxsName completed an unknown-bound array from its initializer only when its type was the bare array, and a const one's cv wraps it; now CtUnqual. (2) The const's initializer was evaluated raw when the worklist had not reached it: the call resolved by name took the wrong std::size (\"an unresolved name: value\"). The new CxsConstInitOnUse runs CxsVarInit for a namespace-scope const or constexpr scalar on first use. (3) CxeCall evaluated every argument as a value, and an array that is not constexpr has none. Now a variable argument that cannot be evaluated is bound opaquely to a reference parameter (reading through it fails, CxeEnvOpaque), and to anything else it fails as before. CrashRecoveryContext.cpp compiles; Signals.cpp now stops at __builtin_log10 (C stage). Test test/cpp17/array_bound_from_a_const_initialized_by_a_constexpr_call.cpp."
---
