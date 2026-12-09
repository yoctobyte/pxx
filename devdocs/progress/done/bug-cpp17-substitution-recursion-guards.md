---
slug: bug-cpp17-substitution-recursion-guards
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: with decltype evaluated at parse time, <unordered_map> recursed forever through __and_ base resolution and a dependent alias
status: done
---

# Recursion guards

CxtResolveInstanceBases skips instances with dependent arguments and does not re-enter for the same class; isolated decltype evaluation needs known arguments and nests at most 12 deep; CxtSubstType fails as a substitution failure past depth 600 (g++ stops at 900).

Row: cpp17/template_decltype_members.
