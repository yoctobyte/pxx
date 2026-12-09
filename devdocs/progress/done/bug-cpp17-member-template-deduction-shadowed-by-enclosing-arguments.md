---
slug: bug-cpp17-member-template-deduction-shadowed-by-enclosing-arguments
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: Q<F>::ne(f) inside a member template g<F> of a class template: 'could not deduce T' (std::function _M_not_empty_function)
status: done
---

# A member template of an instance named inside another member template

Instantiating Q<int> while g<F>'s body was being instantiated cloned ne's
type with g's binding still on the stack; ne's own T has the same depth and
index as g's F, so it was substituted to int before deduction could run.
`CxtInstantiateClass` now hides the stack below its own bindings
(CxtCtxBase): a class instance's members see only its arguments and its
enclosing templates'.

Row: cpp17/template_packs (found by workstream A and C).
