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

## 31 Dec: compiles now (1089 s), still slow (branch claude/tempeh2, after the RC pin)

Profiled with an FPC -g build under gdb sampling: the time was the vtable
builder. CxaVDeclared mangled a raw key per virtual function of the class
on every call, and CxaVtMethods called it per slot and per class of the
primary chain (a thousand and more virtual functions here); it also cut
the slot list's head off a long string per slot. Now CxaVKey is made once
per function and CxaVDeclared reads a (class, key) hash table.
Result: no finish in 2400 s -> 1252 s (key memo) -> 1089 s (table),
rc 0, the object byte-identical between the last two. Then CxaSlotList's
membership test (Pos over the growing slot string, per function) became
a hash set: 273 s, the object byte-identical again. 4.5 minutes is in
line with the other large clang units; done unless the census says
otherwise.
