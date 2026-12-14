---
title: "C++17: a condition declaring a reference to a class was not converted to bool"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "Regression from f3bc2f9ef6 (condref). `if (auto const &loc = this->BmiLocation)`, a cm::optional<std::string>, emitted `if ((*loc))`: the struct itself, rejected by the C stage ('a condition needs a scalar operand'). CxsCondExpr now adds the contextual bool conversion for a reference to a class as well as for a class. cmake's cmCxxModuleMapper.cxx and cmFindBase.cxx compile again (reported by pxx2's cmake census on ebbfa1d1bc)."
---

# Cause

`CxsCondExpr` (compiler/cxx_sema.inc) set the condition's conversion (B of
the declaration statement) only when the declared type was a class. Before
f3bc2f9ef6 a reference condition emitted the C pointer, which compiled but
was always true. Now the emitter tests `(*r)`, and for a class that needs
`operator bool`.

# Test

`test/cpp17/condition_declaring_a_reference_tests_the_referenced_value.cpp`
gains a `std::optional<std::string>` reference condition: g++ prints
`... -1 5`.
