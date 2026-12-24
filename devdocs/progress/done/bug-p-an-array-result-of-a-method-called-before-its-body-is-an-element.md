---
summary: "a method returning an array, called above its own body or through an interface, was typed as one element"
type: bug
prio: 65
track: P
---

# a method returning an array, called above its own body or through an interface, was typed as one element

**Status: fixed 2026-12-24 (dupwt).** `a := G` was refused; `Length(G)` answered 0 with no diagnostic. The class
declaration recorded the element type only and the body filled in the rest. Both
declaration sites now use the parse that routines use (ParseFuncReturnTypeShape).

Tests: test_method_array_result_before_its_body, test_generic_method_returns_its_array.
