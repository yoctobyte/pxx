---
summary: "Overloads equal at a `[...]` argument were settled by declaration order"
type: bug
prio: 45
track: P
---

# Overloads equal at a `[...]` argument were settled by declaration order

**Status: fixed 2026-12-24 (dupwt).** When several overloads take the list equally well the remaining arguments now decide; one-character lists prefer `array of char`; a plain variable in the list counts by its type. Tests: test/test_bracket_overloads_tie_by_the_other_arguments.pas, test/test_bracket_overloads_char_against_string.pas.
