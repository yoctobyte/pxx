---
slug: bug-cpp17-static-member-template-args-and-trivial-dtor
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-10
owner: pxx
summary: a class template's static member as a template argument folded wrong (std::function _Local_storage); __has_trivial_destructor missing
status: done
---

# Static members as template arguments; trivial destructors

- Folding a name under a template context looks it up from the context's
  class (CxtCtxScope, shared with isolated decltype).
- sizeof of a class not laid out yet lays it out on demand
  (CxeLayoutHook = CxbLayout), as instances are made while parsing.
- Class instances are keyed on folded values (`true` is 1), and a value
  still an expression keys by its node, never as 0.
- The parse-time specialization hook makes no instance while a value
  argument does not fold yet.
- __has_trivial_destructor ([class.dtor]/8).

Still open: nested Base::Mgr<F> with `pick(Local())` overloads (pxx2's
reduction) and same<M<int>::L, ic<bool, true>>.

Row: cpp17/template_static_member_args.
