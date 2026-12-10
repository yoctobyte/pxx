// A class operand not reference-related to T binds T & directly through a
// conversion function returning an lvalue reference ([dcl.init.ref]/5.1.2;
// gcc value_range to vrange &, ipa-prop range_of_expr).
#include <stdio.h>
struct vrange { int k = 4; };
struct value_range { vrange r; operator vrange &(); operator const vrange &() const; };
value_range::operator vrange &() { return r; }
value_range::operator const vrange &() const { return r; }
struct rq { virtual bool roe(vrange &v, int e, void *s = 0) { v.k += e; return true; } };
int f(const vrange &v) { return v.k; }
int main() { value_range vr; rq q; rq *p = &q; p->roe(vr, 3); const value_range cv; printf("%d %d\n", vr.r.k, f(cv)); }
