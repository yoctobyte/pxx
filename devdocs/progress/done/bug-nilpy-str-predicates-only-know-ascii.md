---
track: N
prio: 45
type: bug
blocked-by: []
status: done
owner: "pxx-nilpy (session, worktree ~/pxx-nilpy3)"
summary: "SILENT: 'é'.isalpha() is False, and isalnum, isupper, islower, isdigit, isnumeric and istitle read bytes too; isdecimal and isidentifier are missing (AttributeError at run time)."
---

# The str predicates only know ASCII

Found 2026-12-23 beside `isprintable`. `pystr_isalpha` and friends loop over
bytes with ASCII ranges, so any non-ASCII letter answers False with no
diagnostic. upper(), lower(), title() and isprintable() do know Unicode.
`isdecimal` and `isidentifier` are listed for dir() but have no body.

Oracle: CPython over chr(c) for every c, as test_nilpy_repr_unicode_printable
does for isprintable. The tables there (flip points as Words, binary search)
are the shape to reuse; mind the ESP image size.

## 2026-12-23: done

One class table (`PyUniClass`, 2439 runs, 7 KB) answers all of them, equal to
CPython 3.14 on every code point; isdecimal and isidentifier are in. On ESP the
table stops at U+05FF, for the flash: a letter past that is still False there.

Test: test_nilpy_str_predicates_unicode.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
