---
summary: "procedure p(const e: S5 = five) called without e, or with another argument left out, got zero bytes"
type: bug
prio: 85
track: P
status: done
---
# The default value of a short string parameter arrives empty

The literal was passed in its own layout, with an eight-byte length. It is now lowered as
an argument written in the call.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_default_values_of_short_string_parameters.pas`, `test/test_short_string_defaults_in_every_spelling_of_a_call.pas` (compared with fpc).
