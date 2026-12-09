---
slug: bug-cpp17-destructor-names-and-pseudo-destructors
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: p->~T() looked up a member literally named ~T; is_destructible (and std::vector<int> v(n)) failed, scalar pseudo-destructors were errors
status: done
---

# Destructor names

CxsMember resolves `~T` to the class's declared destructor `~K`; without
one (a scalar, an implicit destructor), and in unevaluated operands, it is
a pseudo-destructor call of type void(). CxgCallExpr emits a
pseudo-destructor call as no effect. libstdc++'s
__do_is_destructible_impl::__test now detects destructible types.

Row: cpp17/destructor_names.
