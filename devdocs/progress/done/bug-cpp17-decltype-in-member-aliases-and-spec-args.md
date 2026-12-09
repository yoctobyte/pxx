---
slug: bug-cpp17-decltype-in-member-aliases-and-spec-args
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: decltype in a class template member or a partial specialization argument was never evaluated (__is_allocator, __result_of_impl::_S_test)
status: done
---

# decltype in members and specialization arguments

CxtSubstType evaluates such a decltype in isolation once the arguments are known, its names looked up from the pattern class (a partial specialization's class found from its template scope). CxtDecltypeOf is installed before parsing, since instances are made while parsing. A failure inside it is a substitution failure: sema errors in probe mode (CxtProbe) mark CxtProbeFailed and return; the one-line CxsError sites now Exit after the call (no change when CxsError halts).

Row: cpp17/template_decltype_members.
