---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: CxsCallArgs read the conversions of whatever overload resolution ran last; an instantiation between resolving a call and converting its arguments left them empty and the compiler segfaulted (llvm DirectedGraphTest)
---

# Call arguments were converted by a clobbered resolution

CxsCall resolves a call (CxsResolveOrDie), sets the call's type from
the callee's return type, marks the callee used, then converts the
arguments (CxsCallArgs). CxsCallArgs reads the conversions from the
global CxoConvKind / CxoConvDecl. Preparing the return type or the use
can instantiate code that resolves calls of its own. In llvm
DirectedGraphTest, `scc_begin (&DG)` (under make_range, in a range-for)
was followed by two `std::declval ()` resolutions with no arguments.
CxsCallArgs then indexed empty arrays and the compiler segfaulted. With
another call's conversions of the same length it would have converted
silently by that call's.

Fix:
- compiler/cxx_overload.inc: CxoResolve counts resolutions
  (CxoResolveSerial).
- compiler/cxx_sema.inc: CxsResolveOrDie records the call node and the
  serial (CxsResolvedFor, CxsResolvedSerial). When CxsCallArgs finds the
  arrays too short, or another resolution ran since its call's, it
  recomputes each argument's conversion from its parameter (CxoIcs).

That case occurs once in DirectedGraphTest.cpp. The unit now compiles
past it, then stops at a template-lane error (`adl_begin`, scc_iterator;
see pxx's SCCIteratorTest work).

Test: test/cpp17/call_arguments_convert_by_their_own_resolution_after_an_instantiation.
It is the shape the trigger came from. The exact trigger was not reduced,
and the published compiler also passes this test.
