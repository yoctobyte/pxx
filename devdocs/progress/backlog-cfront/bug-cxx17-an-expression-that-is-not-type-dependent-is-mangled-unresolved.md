---
slug: bug-cxx17-an-expression-that-is-not-type-dependent-is-mangled-unresolved
track: C
prio: 30
type: bug
status: backlog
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
