---
slug: bug-c-a-user-global-named-like-a-crtl-static-reads-crtl-s-value
track: C
prio: 55
type: bug
status: open
found: 2026-12-04
found-by: pxx2 (while fixing bug-a-default-emit-obj-objects-each-keep-private-crtl-state)
owner:
summary: "A user's file-scope global that has the same name as one of crtl's file-scope statics (ctype_tab, pw_fp, tm_buf, asctime_buf, ...) reads crtl's value instead of its own. `int ctype_tab = 42; printf(\"%d\", ctype_tab)` prints 16 in a single-file program; in an --emit-obj object it printed 4695856. A static has internal linkage, so the user's name must be a different object. gcc prints 42. Pre-existing: published compiler latest-5a7d084269 does the same."
---

# A user global named like a crtl static reads crtl's value

```c
int printf(const char *, ...);
int ctype_tab = 42;
int main(void) { printf("%d\n", ctype_tab); return 0; }
```

gcc prints 42. pxx prints 16, both the published latest-5a7d084269 and
master after aebd53c2f5.

crtl is compiled into the same symbol table as the user's unit, so a crtl
`static` and the user's external global with the same spelling resolve to
the same Syms entry, or the user's lookup finds crtl's first. C 6.2.2 gives
each translation unit its own internal-linkage names.

The crtl statics a program can hit this way are listed by
`readelf -sW x.o` on any C object: LOCAL OBJECT before
bug-a-default-emit-obj-objects-each-keep-private-crtl-state, and
`__pxx_crtl_static.*` after it. They include ctype_tab, pw_fp, pw_line,
gr_ent, tm_buf, asctime_buf, wday_abbr and mon_full. Short names like these
are plausible in user code.

Fix direction: a crtl file-scope static should be visible only to crtl's own
lookups (scope it by CDeclIsFromCrtl, the way SymObjRuntimeCopy is set), or
be renamed at declaration.
