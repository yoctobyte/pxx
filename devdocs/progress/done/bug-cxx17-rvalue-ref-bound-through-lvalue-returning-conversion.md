---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a T&& parameter was viable through a conversion function returning an lvalue reference (or a more-cv-qualified one), so `std::string a = v;` with cmake's cmValue (operator const std::string & () const) moved out of the referenced string; CPack's temporary directory option was emptied
---

# Rvalue reference bound through an lvalue-returning conversion function

pxx2 found this from the CPack reds of the all-pxx ctest subset.
cmCPackGenerator.cxx has
`std::string tempInstallDirectory = this->GetOption ("CPACK_TEMPORARY_DIRECTORY");`.
GetOption returns a cmValue, which converts through
`operator const std::string & () const`. pxx chose
`basic_string (basic_string &&)`, emptied the definition, and the next
GetOption gave NULL ("Problem creating temporary directory: /").

For a reference not bound directly, CxoIcs (cxx_overload.inc) recursed
into a user conversion to the referenced class type. It accepted a
conversion function whose result is a reference. By [dcl.init.ref]/5.4.1
that result binds the reference directly, without further user
conversions. An lvalue does not bind T&&, and a more cv-qualified result
does not bind a less cv-qualified reference. Such a sequence is now not
viable, so the copy constructor wins.

Test: cpp17/conversion_function_returning_an_lvalue_reference_copies_not_moves.
It covers conversion functions returning const T&, T&, T&& and T by value,
and overloads on const T& / T&&. The frozen 4cff40e571 compiler prints
`[...] [] []`; the output now matches g++ and is valgrind-clean.
