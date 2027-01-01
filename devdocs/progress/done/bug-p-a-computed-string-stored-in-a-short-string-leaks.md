---
summary: "s := a + b with s: string[N] never freed the temporary, on every target"
type: bug
prio: 75
track: P
status: done
---
# A computed string stored in a string[N] leaks

`s := gs + chr(66)`, `s := F`, `str(n, s)`, `P(a + b)` with a ShortString parameter:
the characters were copied and the computed string was never released, 32 bytes or
more each time, in every version since at least July. One hidden local per routine
now owns it (`IRBindForFrozenStore`).

Fixed 2027-01-01. Test: `test/test_computed_strings_into_short_strings.pas` (compared with fpc).
