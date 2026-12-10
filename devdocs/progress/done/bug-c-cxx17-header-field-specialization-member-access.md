---
title: "C++17: member access through a header field of an uninstantiated specialization type"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: a field's specialization type is instantiated on member access

gcc's emit-rtl.cc failed at
`tree *namep = cfun->gimple_df->decls_to_pointers->get (base);` with
"member access on a non-class (hash_map<...>)".

The field, gimple-ssa.h's `hash_map<tree, tree> * GTY((skip(""))) decls_to_pointers;`,
still had its parse-time type, a ctkSpecial (a specialization not yet
instantiated). Sema instantiates a variable's type when its name is used
(CxsName: CxsResolveT), but CxsMakeMember used a field's type as it was.
`->get` found no class. Worse, `int i = *g->decls_to_pointers;` was accepted.

Fix: CxsMakeMember runs CxsResolveT on the field's type before reading it.
CxsResolveT only replaces non-dependent specializations, so a class
template's own fields are unaffected.

Why the parser left this particular field uninstantiated, when a struct
with the same field written next to it got the class at once, is not
understood. A standalone file with the same shape (a forward declaration
carrying the default, the default going through a partial specialization,
a pointer to an incomplete union as the key, the specialization named
nowhere in the main file) gets the class at parse time. So
`test/cpp17/header_field_specialization_member_call.cpp` (+ `.h`) covers
member calls through such a field, but does not reproduce the original
trigger. emit-rtl.cc does.
