---
summary: "C: in a constant expression '\\xfe' was an unsigned long, so '\\xf0' / 4 and '\\xf0' < 0 were wrong, and an enumerator of that value had 8 bytes"
type: bug
prio: 45
track: C
status: done
---
# A negative character constant folds as unsigned long

The folder took every negative integer token for a literal of 2^63 or more. The lexer marks the character constant now.
Test: `c_a_negative_character_constant_is_an_int`.
