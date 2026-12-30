---
prio: 80
type: bug
status: done
---
# C, C++: an address-of can lose its ampersand

`CDerefNoop` remembered, per syntax-tree node, that a unary `*` had returned its
operand unchanged (a function pointer's dereference), so that `&*fp` is `fp`.
Node numbers are used again later in the same compilation, and the marks were
never cleared: when the operand of a later `&x` got a marked number, `&x`
compiled as `x`. Which file is hit depends only on how many nodes came before.

Seen as a refusal ("an assignment between a struct and a scalar") on a generated
700-line C++ file; the same file with one more or one fewer function compiled.
With a scalar operand it would have been wrong code without a message; that was
never observed (seven smaller programs tried).

Fixed: only the node the last unary `*` returned is remembered, and `&` clears it
before it parses its operand. Since 081c7a7045 (2026-12-13).
Test: test/cpp17/an_address_of_after_function_pointer_dereferences_keeps_its_ampersand.cpp
(the published compiler refuses it; the pin does not, its node numbers differ).
