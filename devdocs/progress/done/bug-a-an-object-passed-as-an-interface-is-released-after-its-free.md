---
summary: "P(Obj); Obj.Free with P(const x: IFoo) crashed: the argument's reference was let go after the Free"
type: bug
prio: 70
track: A
---

# An object passed as an interface was released after its Free

**Status: fixed 2026-12-25 (dupwt).** The conversion of a class argument to an
interface parameter counted the object and let go at the end of the routine
(for the main program: at exit). So

    o := TIm.Create; P(o); o.Free;

released a freed object: a segfault, in released compilers too. fpc lends the
object. Now a `const` or `constref` parameter gets the instance uncounted and a
value parameter counts its own copy for the length of the call.

An object constructed in the argument, `P(TIm.Create)`, has no other owner. It
is counted and let go at the end of the statement; fpc leaks it when P keeps no
reference.
