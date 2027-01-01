---
summary: "o.Name + x, Name a virtual method returning string[N], read the length as eight bytes: crash or out of memory"
type: bug
prio: 90
track: P
status: done
---
# A short string that a virtual method returns cannot be concatenated

`IRFrozenKindOfAddr` knew the result of a direct and an indirect call, not of a virtual
one. Every reader of the length goes through it.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_short_strings_that_virtual_methods_return.pas`, `test/test_results_of_virtual_methods_of_every_kind.pas`, `test/test_results_through_interfaces_properties_and_class_references.pas` (compared with fpc).
