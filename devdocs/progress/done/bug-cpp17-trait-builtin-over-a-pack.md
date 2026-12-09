---
slug: bug-cpp17-trait-builtin-over-a-pack
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: __is_constructible(_Tp, _Args...) in a template never expanded _Args..., so is_constructible<int, int&&> was false and pair/string constructors SFINAEd out
status: done
---

# Trait builtins over a pack

CxeEval's cnkTypeTrait expands a pack operand element by element (CxtPackIdx), as CxtSubstArgs does. Once __and_ evaluated for real (85fb947faf) this made every pair constructor non-viable.

Row: cpp17/template_decltype_members.
