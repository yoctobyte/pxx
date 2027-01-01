---
summary: "a := f, f returning array[..] of Variant: the next call released the element again that had moved into a"
type: bug
prio: 90
track: P
status: done
---
# A call returning an array of Variants clears another variable

The call's hidden result was cleared as if it were one Variant, before each call. Copies
changed, or the program crashed; f of `array[..] of array of Variant` crashed when stored
through a parameter. `f[2]` was taken for an index on a Variant.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_array_results_stored_through_a_parameter.pas`, `test/test_functions_returning_arrays_of_variants.pas`, `test/test_an_index_on_a_result_that_is_an_array_of_variants.pas` (compared with fpc).
