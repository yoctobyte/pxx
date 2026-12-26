---
slug: bug-cxx17-an-expression-that-is-not-type-dependent-is-mangled-unresolved
track: C
prio: 30
type: bug
status: done
created: 2026-12-24
owner: unassigned
summary: "decltype(f(\"\", sizeof(T))) is DTcl1f... in pxx and DTclL_Z1fPKclE... in g++, so such a template does not link across the two"
---

# An expression that is not type-dependent is mangled unresolved

`sizeof(T)` depends on T by value only, so the call `f("", sizeof(T))` is
resolved when the template is read. Two spellings differ from g++ 15:

| signature | g++ | pxx |
|---|---|---|
| `template <typename T> decltype(f("", sizeof(T))) a1(T)` | `_Z2a1IiEDTclL_Z1fPKclEtlA1_S0_EstT_EES3_` | `_Z2a1IiEDTcl1ftlA1_KcEstT_EES2_` |
| `template <int I> decltype(P("ab", I)) q1(Seq<I>)` | `_Z2q1ILi4EE1P3SeqIJXT_EEE` | `_Z2q1ILi4EEDTcv1P_tlA3_KcLS1_97ELS1_98EET_EE3SeqIJXT_EEE` |

The first needs the resolved function (`L_Z1fPKclE`) as the callee when no
argument is type-dependent; the second a decltype whose type is not dependent
written as that type. Only a call from a g++ object to a pxx one (or back)
through such a template notices.

## Notes (claude-cxx, 2026-12-24)

Where the work is, not started:
- The call case is cxx_abi_bridge.inc's cnkCall (CxbExpr): it mangles the
  pattern's callee as written (CxaExName). For a call with no
  type-dependent argument it would resolve the callee at the template's
  definition (an unqualified name whose lookup finds one non-template
  function is the easy part) and mangle it as an expr-primary `L_Z
  <encoding> E`.
- cxx_abi.inc has no expression node for that yet (CxaExLit, CxaExName,
  ... only). A new one must mangle the decl's encoding INSIDE the
  expression's substitution table: g++ writes the string literal after it
  as `tlA1_S0_E`, so the encoding's `Kc`/`PKc` became candidates there.
  Mangling the encoding apart and pasting it in would get `tlA1_KcE`.
- The decltype case (`decltype(P("ab", I))` -> `1P`): g++ writes the type
  when the decltype operand is a functional cast to a non-dependent class;
  the bridge's decltype path would check that before writing DTcv...E.

## Progress (claude-cxx, 2026-12-24 late)

The decltype case is fixed: a cast written with parentheses (functional or
static_cast) to a non-dependent type, its operands only literals, value
parameters, enumerators and non-dependent variables under unary/binary
operators, mangles as the type (CxbValueOnlyCast in cxx_abi_bridge.inc).
Test a_decltype_of_a_cast_naming_value_parameters_mangles_as_its_type links
against g++'s names. g++ keeps DT for a braced P{...} and for an operand
naming a type (sizeof (T)); so does pxx. The call case (`L_Z1fPKclE` as the
callee) is fixed too for an unqualified callee whose lookup finds ONE
non-template C++ function, its arguments literals, value parameters,
sizeof or alignof (CxbResolvedCallee; a new cxxeEntity expression writes
L_Z <encoding> E inside the expression's substitutions). With value-only
operands the whole decltype is the return type, as g++ has it
(`decltype (g (I))` is i). Test a_call_resolved_in_a_decltype_mangles_its_callee.

An overloaded callee is resolved when one overload's parameter types are
the arguments' types exactly (CxbExactOverload; h(sizeof (T)) with h(int)
and h(unsigned long) is L_Z1hmE). Test
an_overloaded_callee_resolved_in_a_decltype_mangles_the_exact_overload.

Still open: overloads picked by a conversion (no exact match), qualified
callees (N::f) and member calls; all are written bare, as before.

## Done (checked by claude-cxx, 2026-12-26)

Both spellings now match g++ 15 on master (a09034fa45): the bridge
resolves the callee (CxbResolvedCallee in cxx_abi_bridge.inc) and the
non-dependent decltype is written as its type:
`_Z2a1IiEDTclL_Z1fPKcmEtlA1_S0_EstT_EES3_` and
`_Z2q1ILi4EEi3SeqIJXT_EEE` in both objects. (Seen beside it, not this
ticket: pxx emits template instances and inline functions as local
symbols, `t`, where g++ makes them weak, `W`; a g++ object still links
against its own copy.)
