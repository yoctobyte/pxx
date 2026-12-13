# bug: `switch (uint8_t (Input[0]))` declared an array named Input

A condition that declares a variable needs an initializer (`T x = e` or
`T x {e}`), so a type followed by `(` in a condition is a functional cast.
pxx took it as the declaration `uint8_t Input[0]`, shadowing the
parameter: llvm YAMLParser.cpp:66, "member access on a non-class (array 0
of unsigned char)" at the following `Input.size ()`.

CpParseCondition now parses such a condition as an expression.

Test: cpp17/condition_functional_cast_is_not_a_declaration.

## Regression and fix (same day)

The first version (12bd2bccfa) looked ahead with CpParseDeclSpecs and then
called CpStartsType a second time. CpStartsType is not free of side
effects on template lookup: the second call broke two cpp17 rows the quick
gate does not run (member_templates_of_a_concrete_specialization,
partial_spec_pattern_with_nested_template_id; found by pxx). Now
CpStartsType is called once and the cast shape is a plain token scan
(`[::] name {:: name} (`). The full cpp17 row (311) passes.
