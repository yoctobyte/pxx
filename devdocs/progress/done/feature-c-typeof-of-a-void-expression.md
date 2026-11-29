---
slug: feature-c-typeof-of-a-void-expression
track: cfront
prio: 50
type: feature
status: done
owner: pxx2
created: 2026-11-29
closed: 2026-11-29
found-by: pxx2 (umbrella-pxx-compiles-systemd: 7 units stopped at "typeof of an untyped expression")
tags: [cfront, typeof, gnu]
summary: "typeof(*p) of a void * is void (GNU C), so `const typeof(*vp) *` is `const void *`. systemd's const_generic() writes exactly that around bsearch_safe_internal (sort-util.h, typesafe_bsearch); pxx refused it as an untyped expression. Now isVoid, as the `void` keyword. The code landed as b9a80f90da (found independently for virtio); this ticket adds systemd's shapes as row c_tyvoidx26 against gcc."
---

# typeof of a void expression

typesafe_bsearch expands to `_Generic(0 ? (b) : (void *) 1, const void *:
(const typeof(*bsearch_safe_internal(...)) *) (...), void *: (...))`. The
dereference of a `void *` call result has type void in GNU C. pxx's typeof
expression arm saw tyUnknown and refused it.

The expression arm now recognises `*e` whose pointee pxx has no kind for,
and gives the keyword's answer (isVoid). pxx2's own arm (single-level
pointers only) was dropped at rebase in favour of b9a80f90da's, which came
first on master and covers the same cases; this ticket's test
(test/c_typeof_void_expr.c, row c_tyvoidx26: bsearch result, ?: arm) passes
on it.

Two gaps, measured and left:

- typeof of a CALL of a void function is still int. A C proc records a void
  return as tyInteger (ParseCSubroutine: "void return: value slot unused")
  and keeps no other trace. systemd doesn't need it.
- typeof drops a pointee's const: `typeof(*cvp)` of a `const void *` is
  `const void` in gcc and `void` in pxx. The test avoids it, and systemd
  writes the const itself.
