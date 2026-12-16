---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a function template declared before its definition did not convert to a function pointer
---

doctest's TEST_CASE_TEMPLATE declares `template <typename T> static void func ();`, defines it after, and registers `TestCase (func<Type>, file, line, ...)` with a `void (*) ()` parameter. The declaration and the definition are not chained (CtDPrev), so the name's overload set held two templates; both specialized to the target type, CxsAddrOfOverload counted two and took neither: "no viable function for a call to TestCase" in 13 nlohmann unit tests (pxx2's census6). Also `take (func<int>)` and `funcType p = func<short>;`. Templates in the same scope under the same name with as many parameters are one candidate now, the defined one's specialization kept. latest-caeb01cfcd: no viable function for a call to TestCase.

Test: cpp17/function_template_declared_then_defined_converts_to_a_function_pointer.
