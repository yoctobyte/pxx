---
title: "C++17: `lang_hooks::X` past a same-named variable; `friend class X;` declares X in the namespace"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: two lookup fixes from the gcc census

1. gcc c-ppoutput.cc: `extern struct lang_hooks lang_hooks;` and then
   `lang_hooks::PT_begin_pragma`. A name before `::` finds only namespaces,
   types and templates ([basic.lookup.qual]/1). `CpParseQualifier` skipped
   a variable only by moving to the parent scope, but the struct sits in the
   same scope, one step down the CtDShadow chain. It now looks there first.
   Failure was "`lang_hooks` is not a namespace or class".
2. gcc gimple-array-bounds.cc: `array_bounds_checker` declares
   `friend class check_array_bounds_dom_walker;` before that class exists.
   pxx declared the friend's class in the befriending class's scope, so
   `check_array_bounds_dom_walker w (this)` inside a member found that
   empty class ("no constructor takes ptr(array_bounds_checker)"). A
   friend's new class now goes to the innermost enclosing namespace
   ([namespace.memdef]/3), and the definition there later is the same
   class.

c-family/c-ppoutput.cc and gimple-array-bounds.cc compile.

Test: `test/cpp17/qualifier_past_variable_and_friend_class.cpp` in the
`--cxx17` row.
