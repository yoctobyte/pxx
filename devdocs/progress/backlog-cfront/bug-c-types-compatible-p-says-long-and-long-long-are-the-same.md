---
prio: 30
type: bug
status: backlog
---

# C: `__builtin_types_compatible_p(long, long long)` is 1 on x86-64

gcc says 0; so do `long *` against `long long *`, and function pointers that
differ only there. CParseOneTypeKey (cparser.inc) keys by TTypeKind, which has
one kind for both. CDeclLongRank right after ParseCDeclType has the answer,
and since batch 233 typeof carries it through casts, calls and pointers.

Check it with a Linux build: wherever a rank is still lost, two equal types
would become different, and __same_type() sits under BUILD_BUG_ON.
