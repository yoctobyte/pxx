---
title: "C++17: an implicit constructor's member-initializer temporary was destroyed in the caller"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "The out-of-line implicit default constructor (cximpl_ctor_*) now destroys the full-expression temporaries of its member initializers itself; the caller named an undeclared t0."
---

# Symptom

cmake's `cmDebuggerExceptionManager.cxx` failed at the C stage: `undeclared
identifier 't0'` in `HandleExceptionInfoRequest`. `dap::ExceptionInfoResponse`
has no user constructor and the member initializer
`std::string breakMode = "never"`, which builds a `std::allocator<char>`
temporary for the string constructor.

# Cause

`CxgDefaultInit` emits the implicit default constructor as its own C function,
`cximpl_ctor_<tag>`. It saved and restored the temporaries' declarations
(`CxgTemps`), but the full-expression destructor list (`CxgFT`) stayed as it
was. So the allocator's `_ZNSaIcED1Ev(&t0)` was flushed by the caller's
statement, after the call to the constructor, naming a `t0` that only the
constructor declared.

# Fix

`CxgDefaultInit` marks the list before the prologue, then emits the
destructors made since that mark at the end of the constructor's body, and
pops them off the list (`compiler/cxx_emit.inc`).

# Test

`test/cpp17/implicit_constructor_destroys_its_member_initializer_temporaries.cpp`:
g++ prints `never 0  | always boom e1`; the frozen pxx emits C that does not
compile.
