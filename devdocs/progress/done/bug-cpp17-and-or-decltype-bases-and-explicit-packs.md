---
slug: bug-cpp17-and-or-decltype-bases-and-explicit-packs
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: std::__and_/__or_ had no value (decltype base of a call); explicit pack arguments, C-variadic templates and alias packs over value arguments failed
status: done
---

# std::__and_ and what it is made of

`template<class... B> struct __and_ : decltype(__detail::__and_fn<B...>(0))`
needed, in order:

- C-variadic function templates (`__and_fn(...)`): the ellipsis takes the
  remaining arguments (CxtDeduce).
- explicit arguments for a parameter pack (`__and_fn<B...>(0)`): the pack
  takes the rest (CxtDedStart); explicit non-dependent specializations bind
  as their instances (CxtConcreteType), so `tt = ic<bool, true>` mangles
  `2icIbLb1EE` and not `L?0E`.
- a pack expanded through a value argument (`enable_if_t<bool(B::value)>...`):
  CxtTypePackLen looks into value arguments' expressions and into
  `typename X::y`.
- a class instance's decltype base: resolved under the instance's arguments
  in an isolated clone (CxiDecltypeIsolated), also lazily for instances made
  while parsing (CxtResolveInstanceBases, called from CxsPrepClass and
  member lookup).
- sema does not odr-use a function named in an unevaluated operand
  (CxsMarkUsed), so `__and_fn`, declared only, needs no definition.

Row: cpp17/template_and_fn. pair now reaches its constructor overload set
("no viable function for pair"), the next item.
