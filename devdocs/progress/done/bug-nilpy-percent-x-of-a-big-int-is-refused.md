---
track: N
prio: 30
type: bug
blocked-by: []
status: done
owner: ""
summary: "`\"%x\" % (1 << 500)` raises ValueError: format spec \"x\" on an arbitrary-precision int is not supported. bin() of the same value works."
---

# `%x` of an arbitrary-precision int is refused

Found 2026-12-23. Loud, at run time. `bin(1 << 5000)` works, so the digits are
reachable; also check `%o`, `%X`, `format(n, "x")` / `"b"` / `"o"` / `"#x"`,
and f"{n:x}". bin() of a big int also looked quadratic (10000 bits: 1.5 ms).

## 2026-12-23: done

x, X, o and b of any int, in `%`, format() and f-strings. The same code had
silent errors, fixed with it: `_` grouped hex, octal and binary by three;
zero padding ignored the separators; width and precision counted bytes, so
`f"{'\u00e9':>5}"` came out a column short; `{inf:.1f}` printed 309 digits. New:
the `=` alignment, a non-ASCII fill, `%c` of a str.

Test: test_nilpy_format_spec_against_cpython.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
