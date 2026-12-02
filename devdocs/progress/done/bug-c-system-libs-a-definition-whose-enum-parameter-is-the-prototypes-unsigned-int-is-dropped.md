---
title: "C, --system-libs: a definition whose enum parameter is the prototype's unsigned int was dropped"
status: done
owner: claude-dupwt
prio: 85
area: cfront
---

drm-kmod's drm_print.h declares
`void __drm_dev_dbg(struct _ddebug *, const struct device *, unsigned int category, const char *func, const char *format, ...)`
and drm_print.c defines it with `enum drm_debug_category category`. C
6.7.2.2p4 makes an enum compatible with its underlying type, which gcc picks
as `unsigned int` for an enum with no negative constant, so this is one
function.

Under --system-libs (every GPU-driver and rump object) the C frontend looks up
an earlier row with an exact per-parameter TypeKind compare (the
forceSystemExternal arm of the function-declaration parser). The enum's kind is
not `unsigned int`'s, so the definition registered a SECOND row of the same
name. Calls bound to the prototype's row, an undefined import, and the body
was emitted under no symbol. The object compiled clean; the failure showed only
at link time: `undefined reference to __drm_dev_dbg` from six i915 objects when
linking a pxx-built drmhost-i915. A hosted program fails at load time:
`symbol lookup error: undefined symbol: dbg`.

Fix (cparser.inc, CSysExternIntKindsAgree): two integer kinds of the same slot
size, neither a pointer, also match. Pointers and floats still have to agree
exactly. The default (non-system-libs) path already merged these by name.

Test row c_slenum26 (gcc's output, built --system-libs): a variadic function
and a static, each with an `unsigned int` prototype and an enum definition,
with a call written before the definition.
