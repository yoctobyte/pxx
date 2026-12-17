---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: __is_base_of (std::is_base_of) was false when the path to the base went through a base written as a template-id not yet instantiated; llvm formatv then picked missing_format_adapter and crashed
---

# is_base_of through a template base not yet instantiated was false

CxrIsBaseOf (compiler/cxx_traits.inc) walked CtDBases with
CxrClass (CtBType). A base written as a template-id that has no instance
yet (`struct G : Plain<int> { };`, or `struct Format :
FormatAdapter<int>` before anything instantiated FormatAdapter<int>) gives
no class, so the walk stopped there and the trait was false.

unittests/Support FormatVariadicTest.cpp asserts
`uses_format_member<Format>::value` at namespace scope, before Format's
base is instantiated. pxx memoized false. formatv("{0}", Format(1)) then
chose build_format_adapter's missing_format_adapter overload. The object
it built was not what formatv_object expects, its format string was
garbage, and the test crashed in memchr. Without that static_assert the
base was instantiated first and the test passed.

Fix: the base type goes through CxsResolveT first, which instantiates a
template-id, as CxrTrivDtor already does for an element type.

Test: test/cpp17/is_base_of_through_a_template_base_not_yet_instantiated.
The published compiler fails on it.
