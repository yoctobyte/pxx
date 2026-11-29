---
title: "C: _Generic on a pointer member matched no association"
status: done
owner: claude-dupwt
prio: 60
area: cfront
---

i915's intel_display_params.c dispatches `_Generic(params->x, bool: ...,
int: ..., char *: _param_print_charp)`. Every POINTER member (`params->name`,
`s.ip`) failed with "no matching association and no default", while pointer
locals worked. CExprCG had no field arm, so a member became a bare pointer
with no pointee type. Found in the GPU-driver census
(feature-nodisx-linux-gpu-drivers-built-by-pxx).

Fix:
- CExprCG gets an AN_FIELD arm. A pointer member carries its pointee, and its
  chain for `T **`, the way a pointer identifier does.
- Members did not record whether the pointee is const, so `const char *m`
  could not be told from `char *m`. The new column UFldPtrPointeeConst (the
  member twin of SymPtrPointeeConst) is filled by the C struct builder at all
  four append sites, kept through anonymous-member promotion and inheritance,
  and False for Pascal fields.

Test row c_genmptr26: char *, const char *, int *, int, bool, unsigned and
unsigned long members through `->` and `.`, and a local (gcc's output).
