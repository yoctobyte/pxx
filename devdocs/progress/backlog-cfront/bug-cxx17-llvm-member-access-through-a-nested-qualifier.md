---
slug: bug-cxx17-llvm-member-access-through-a-nested-qualifier
track: C
prio: 40
type: bug
status: backlog
created: 2026-12-25
owner: unassigned
summary: "`obj.Nested::member` (TLI.ReciprocalEstimate::Disabled): the qualifier is looked up in the enclosing scope, not the object's class"
---

# obj.Nested::member: the qualifier is the object's class's member

llvm DAGCombiner.cpp:29196, `TLI.ReciprocalEstimate::Disabled`, fails with
"`ReciprocalEstimate` is not a n[amespace or class]". Model:

    struct T { enum class RE { Disabled = -1, On = 2 }; enum Plain { PA = 7 }; };
    int f (const T &t) { return (t.RE::On == T::RE::On) + (t.Plain::PA == 7); }

g++ accepts it ([basic.lookup.qual]: after `.`, the first name of a
nested-name-specifier is looked up in the object's class as well as in the
context). pxx's parser (CpParseQualifier, cxx_parse.inc, "is not a
namespace or class") looks it up only from where the expression stands, and
the object's type is known only to sema. A fix keeps the unresolved
qualifier's name on the member node (CpMemberCtx) and lets CxsMember look
it up in the object's class.

Found by claude-cxx, 2026-12-25.
