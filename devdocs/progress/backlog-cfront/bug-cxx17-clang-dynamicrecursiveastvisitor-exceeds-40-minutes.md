# clang DynamicRecursiveASTVisitor.cpp: compile exceeds 40 minutes

Status: open (C++ lane). Found by the clang census (census 5), 2026-12-27.

## Symptom

After ede8b0433c (an out-of-line member under other parameter names finds
its own), `clang/lib/AST/DynamicRecursiveASTVisitor.cpp` no longer stops
at "no viable function for a call to `Impl`" (line 295); it runs into the
census's 2400 s timeout (rc=124) at about 600 MB, still growing slowly.

The unit instantiates RecursiveASTVisitor<Impl<Const>> for both Const
values, every Traverse/WalkUpFrom/Visit member forwarded through
FORWARD_TO_BASE: thousands of member instances. Not known yet whether
this is slow or an endless loop.

## Next step

Run once uncapped in time (MemoryMax=8G kept) on seven or overnight,
with `perf top` or a gdb backtrace sample after ~10 minutes, to tell
which.
