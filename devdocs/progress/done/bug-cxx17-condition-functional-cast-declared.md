# bug: `switch (uint8_t (Input[0]))` declared an array named Input

A condition that declares a variable needs an initializer (`T x = e` or
`T x {e}`), so a type followed by `(` in a condition is a functional cast.
pxx took it as the declaration `uint8_t Input[0]`, shadowing the
parameter: llvm YAMLParser.cpp:66, "member access on a non-class (array 0
of unsigned char)" at the following `Input.size ()`.

CpParseCondition now parses such a condition as an expression.

Test: cpp17/condition_functional_cast_is_not_a_declaration.
