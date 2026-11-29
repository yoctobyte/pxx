---
title: "C: a cast to typeof(...) in a constant expression was refused"
status: done
owner: claude-dupwt
prio: 60
area: cfront
---

i915_vma.c calls i915_gem_object_get_dma_address, a statement expression whose
`static_assert(castable_to_type(n, pgoff_t))` expands through LinuxKPI's
type_max(T) = `__type_max(typeof(T))` to casts like `(typeof(pgoff_t))1`. The
constant folder's cast reader (CConstCast) stopped at typeof's own closing
parenthesis: "expected ')'". Even `enum { E = (typeof(5))1 }` failed. Found in
the GPU-driver census (feature-nodisx-linux-gpu-drivers-built-by-pxx).

Fix (cparser.inc, CConstCast): typeof of a TYPE NAME reads that type the same
way, so the width and signedness are known and the value truncates like gcc
(`(typeof(unsigned char))300` is 44, `(typeof(_Bool))5` is 1). typeof of an
EXPRESSION is an unknown type, so the value passes through unchanged. The
parentheses are skipped balanced in both cases.

Test row c_tyofcast26: the real LinuxKPI castable_to_type and type_max chain,
in a static_assert and at run time, plus enum constants (gcc's output).
