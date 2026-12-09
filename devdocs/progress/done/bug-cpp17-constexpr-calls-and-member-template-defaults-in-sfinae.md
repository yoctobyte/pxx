---
slug: bug-cpp17-constexpr-calls-and-member-template-defaults-in-sfinae
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: pair/optional constructors ambiguous: constexpr member function calls in enable_if never evaluated; member-template defaults lost the class's arguments
status: done
---

# SFINAE conditions as libstdc++ writes them

- A constexpr call in a template argument (`_PCCP::template
  _ConstructiblePair<U1, U2>()`) is folded before sema analyses it, so the
  call had no CtNDecl. `CxeCallee` now resolves it under the template context
  (lookup as CxeTemplateName, explicit arguments substituted, specialization
  instantiated) and its body is evaluated with names looked up from its
  parameters.
- `CxtDedFinish` binds the enclosing instance's arguments, so a member
  template's `template<class U1 = T1>` default and its non-type parameter
  types substitute.
- `CxtClassOf` resolves an alias template's specialization (true_type is
  `__bool_constant<true>`), so a value inherited through it is found and
  `make_unsigned_t<long>` / `std::__lg` work.

Row: cpp17/template_constexpr_calls. pair now stops at `__and_fn`
(type_traits:205), the next item.
