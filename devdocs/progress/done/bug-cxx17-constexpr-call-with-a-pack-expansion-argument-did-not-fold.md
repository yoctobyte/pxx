---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: f(Counts...) with Counts a non-type parameter pack, evaluated from a pattern under an instance's arguments (an enumerator), folded 0; llvm TrailingObjects FixedSizeStorage's Size
---

# A constexpr call with a pack expansion argument did not fold

The evaluator evaluated each call argument as one value. In a body that
had been cloned, a pack expansion was already expanded into separate
arguments. A class template instance's enumerator, though, is evaluated
from its pattern under the instance's arguments (CxeEnumerator), and
there `f (Counts...)` still holds a cnkPackExpand node. That argument
failed to evaluate and the enumerator took 0. llvm TrailingObjects'
`enum { Size = totalSizeToAlloc<Tys...> (Counts...) };` gave
`char buffer[Size]` no constant bound.

Fix: compiler/cxx_constexpr.inc. CxeCall expands a cnkPackExpand
argument into one argument per element of the bound pack it names
(CxePackLenIn, via CxtPackLenNamed), evaluating the pattern with
CxtPackIdx set to each element.

TrailingObjectsTest still does not compile: inside the derived class,
`TO::FixedSizeStorage<...>` names the primary template through the
base's injected class name (handed to pxx).

Test: test/cpp17/constexpr_call_with_a_pack_expansion_argument_folds.
The published compiler prints 0 for both enumerators.
