---
slug: bug-cpp17-alias-classof-infinite-recursion
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: std::function, unordered_map and gcc rtl-ssa/insns.cc crashed the frontend: CxtClassOf recursed forever through an alias specialization
status: done
---

# CxtClassOf loop through an alias

CxtClassOf followed whatever substitution of an alias specialization returned; a result that was again an alias specialization (arguments still dependent) is a new type id but no progress, so it recursed until the stack ran out. Now it follows only a class or a non-alias specialization.

Row: cpp17/template_gcc_shapes.
