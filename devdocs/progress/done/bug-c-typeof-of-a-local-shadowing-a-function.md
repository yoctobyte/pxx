---
slug: bug-c-typeof-of-a-local-shadowing-a-function
track: C
prio: 50
type: bug
status: done
owner: pxx2
created: 2026-12-22
found-by: pxx2 (systemd 259 test-netlink.c, umbrella-pxx-compiles-systemd slice 2)
---

# typeof(x) of a local x that shadows a function named x

systemd's test-netlink.c declares `uint32_t index = 2, u32_data;` and
calls `ASSERT_EQ(u32_data, index)`. That macro does `typeof(expr2) _expr2`
and picks a printf format with `_Generic` over the integer types, with no
default. pxx failed: "_Generic: no matching association and no default".

Cause: CRewriteTypeofOfFunction turns `typeof(f)` into a synthesized function
typedef whenever f has a file-scope function declaration earlier in the
file. That includes <strings.h>'s `index`, which crtl's string.h pulls in
when a call needs it, and any user prototype. It ignored a local or
parameter of the same name. Measured before the fix: sizeof(typeof(index))
was 8, sizeof(typeof(strlen)) 8, sizeof(typeof(foo)) 8 next to
`int foo(void);`. gcc gives 4.

Fix: CTyFnShadowedLocally. Inside a body, the rewrite is skipped when
f appears between the start of the enclosing file-scope declaration and the
typeof as `T f` followed by = , ; [ or ). The parameter list counts.

Not covered: a later declarator after a comma (`unsigned a = 1, strlen = 2;`
then typeof(strlen)), and a pointer local (`T *f`). Both keep the old
behaviour (a function type). Test: c_typeof_of_a_local_shadowing_a_function.
