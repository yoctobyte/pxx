---
slug: bug-c-use-before-declaration-accepted
title: "C: a file-scope variable used before its declaration compiles (gcc: undeclared)"
track: c
prio: 30
type: bug
status: done
created: 2026-12-26
found-by: pxx2
owner: pxx2
blocked-by: []
summary: "pxx resolves an identifier against file-scope declarations that come later in the file; C requires a declaration in scope at the use."
---

    int f(void) { return later + 1; }
    static int later = 41;
    int main(void) { return f(); }

pxx builds this and it returns 42; gcc says `'later' undeclared`. Found
when tools/nodisx/ld/ld.c used `outcls` above its declaration: pxx built
it, gcc refused. Code that pxx accepts and every other compiler rejects
is not portable, and a later declaration with another type could be
picked silently.

Likely a symbol lookup that sees the whole file's globals (a pre-pass)
instead of those declared so far. Functions used before a declaration
are a separate matter (C89 implicit declaration, a warning in gcc).

## Done 2026-12-26 (pxx2)

Pass 1 registers every global before pass 2 compiles the bodies, so a body
saw all of them. CRecordGlobalLinkage now records the token of a user
global's first declaration (CSymFirstTok), and a use in a body before it,
in the same module, is refused: `'later' undeclared here: its declaration
comes later in the file`. An extern above the use declares it. Rows
c_use_before_declaration_fail and c_use_after_extern_declaration. Gate
quick (testmgr quick, fixedpoint, FPC seed) passed on seven.
