---
summary: "`c: Char absolute d.c` was a syntax error"
type: bug
prio: 45
track: P
---

# `c: Char absolute d.c` was a syntax error

**Status: fixed 2026-12-24 (dupwt).** The overlay takes the field's offset inside the target, through nested records. A field of a by-reference parameter is refused by name. test_absolute_over_a_record_field, test_absolute_over_a_nested_field.
