---
title: "C++17: a template template default found an instance of the template; the class kept one argument"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `Allocator = xcallocator` after an xcallocator instance exists

gcc's cfghooks.cc failed with "`Lazy` was not declared" at hash-table.h:987,
the out-of-line `hash_table<Descriptor, Lazy, Allocator>::find_with_hash`.
The instance came from copy_bbs → ~copy_bb_data → ~hash_table →
mem-stats.h's release_instance_overhead → hash_map::get → find_with_hash.

The instance class was `hash_table<hash_entry>` with one argument.
CxtCompleteArgs fills in defaults, and for a template template parameter it
calls CxtTTmplDefault. That function looks the default's name up from the
parameter's scope when the parser left no decl on the node. By then a
`xcallocator<...>` instance existed and was found under the same name (a
class decl). Walking CtDShadow from it never reached the template, so the
default counted as not completable. CxtCompleteArgs then returns the list
as written, dropping `Lazy = false` too. Members of that instance had no
binding for `Lazy`.

Fix: CxtTTmplDefault maps a class instance it finds (CtDPattern is a
cdkTemplate) to its template, and records the decl on the default's node,
so later lookups no longer depend on what was instantiated first.

`test/cpp17/template_template_default_after_instance.cpp` covers a class
with a template template default used with one argument after an instance
of the default exists, with out-of-line members naming the later
parameters. That file gets the template at parse time, so it does not
reproduce the original trigger. cfghooks.cc does.
