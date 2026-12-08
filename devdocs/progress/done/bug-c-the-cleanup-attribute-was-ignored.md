---
slug: bug-c-the-cleanup-attribute-was-ignored
track: C
prio: 40
type: bug
status: done
owner: claude-dupwt
created: 2026-12-07
found-by: claude-dupwt (probing what lib/crtl/include/cxxmacros.h can rely on)
summary: "`T v __attribute__((cleanup(fn)))` was lexed and dropped: fn(&v) never ran, so glib's g_autoptr leaked and lock guards never unlocked. Now fn(&v) runs, newest first, at the block's end and before a return (after its value is computed), break or continue that leaves the block."
---

# The cleanup attribute was ignored

gcc runs `fn(&v)` when a local declared `__attribute__((cleanup(fn)))` leaves
its scope. pxx read the attribute like any unknown one and dropped it: the
program compiled and the cleanup never happened -- silently.

Fix:
- compiler/clexer.inc: `cleanup(fn)` records the function (from the
  original text; attrText is lowercased) against the token after the
  attribute, flagged $2000 in CAttrFlags. Token indices move after lexing
  (headers are spliced in), so the entry also keeps the token's SOffset and
  Line; operator tokens share SOffset 0, so each flagged token serves one
  entry.
- compiler/cparser.inc: a local declaration registers each such variable
  with its block depth (CCleanRegister). The block's end appends the calls,
  newest first; `return e` stores e in a temporary, runs every cleanup, then
  returns it; break/continue run those deeper than the enclosing loop or
  switch (CLoopDepthStk).

- A statement expression's own cleanup locals (2026-12-08) run after its
  value is computed into a temporary, which then becomes the value. The
  enclosing declaration skips flagged tokens inside braces, so they are not
  registered a second time at its depth.

Not yet: a goto out of the block (gcc runs the cleanups; pxx does not; a
forward label's depth is unknown at the goto), a struct returned or yielded
by a statement expression past a cleanup variable (refused by name),
file-scope or parameter cleanup (gcc refuses those too).

Test: test/c_attribute_cleanup.c, row c_cleanup (equal to gcc).
