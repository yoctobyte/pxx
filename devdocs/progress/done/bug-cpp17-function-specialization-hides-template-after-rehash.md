---
slug: bug-cpp17-function-specialization-hides-template-after-rehash
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-10
owner: pxx
summary: <stdio.h>+<algorithm>+<functional> failed at functional:411; a function template specialization hid its template after a name-index rehash
status: done
---

# A specialization hides its template after a rehash

Function template specializations (CxtSpecialize) and friend-template
patterns get CtDScope after CtDecl, so they are not in the name index;
but CtNameRehash files every decl with a scope, so after a rehash lookup
of `declval` found a specialization (a plain function) and
`declval<_Args>()...` (functional:411) parsed as a comparison. Bisected by
pxx2 to 5961c6a9a0, which made more specializations while parsing.
Both now carry cdfNoLookup.

Row: cpp17/headers_stdio_algorithm_functional.
