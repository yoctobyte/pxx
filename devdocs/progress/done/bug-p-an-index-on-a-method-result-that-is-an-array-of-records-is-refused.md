---
summary: "o.f[2].s, f a method returning an array of records or objects: no default property available"
type: bug
prio: 50
track: P
status: done
---
# An index on a method result that is an array of records is refused

The index was looked up as the default property of the element. With elements that have
one, the property was called on the array.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_an_index_on_a_method_result_that_is_an_array.pas`, `test/test_default_properties_and_array_results_of_objects.pas` (compared with fpc).
