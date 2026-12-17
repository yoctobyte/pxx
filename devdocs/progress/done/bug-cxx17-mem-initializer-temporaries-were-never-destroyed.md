---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: temporaries made by a constructor's mem-initializers (a by-value class argument of the base or member constructor) were never destroyed; llvm UniqueFunctionTest.MovedFromStateIsDestroyedCorrectly
---

# Mem-initializer temporaries were never destroyed

CxgCtorPrologue builds the mem-initializers as text. Their
full-expression temporaries were registered (CxgFTN) but never flushed,
because no statement boundary followed them in the prologue. A by-value
class argument of the base or member constructor, as in
`D (C t) : B (std::move (t), 0)`, was constructed and never destroyed.
That affected base, virtual-base, member, default-member-initializer and
delegating-constructor initializers alike. llvm's
`unique_function (CallableT Callable) : Base (std::forward<CallableT>
(Callable), ...)` leaked one destruction of the callable
(UniqueFunctionTest.MovedFromStateIsDestroyedCorrectly).

Fix: compiler/cxx_emit.inc. CxgTakeTemps(mark) returns the pending
temporaries' destructions as prologue lines. CxgCtorPrologue takes a
mark before each initializer and appends them after its line.

ADTTests Any/UniqueFunction/FunctionRef/StringRef/IntTest: 73/73.

Test: test/cpp17/mem_initializer_temporaries_are_destroyed_after_it.
The published compiler prints one destruction short in every case.
