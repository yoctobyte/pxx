---
summary: "TList<T> or TArray<T> in a generic function or method was refused"
type: bug
prio: 80
track: P
---

# TList<T> or TArray<T> in a generic function or method was refused

**Status: fixed 2026-12-25 (dupwt).** The types a specialization needs are now declared before the class, or before
the body of a free routine. Generic methods also take more than one type
parameter (Map<T, R>), with constraints. A generic method calling another
generic method with its own T is not expanded yet.
