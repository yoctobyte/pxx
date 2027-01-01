---
summary: "A record of up to 8 bytes returned by a virtual, class virtual, interface or procedural-variable call and passed to a by-value parameter arrived as the address of the result; dynamic arrays from virtual class methods leaked or were refused as arguments"
type: bug
prio: 90
track: P
status: done
---
# A small record from a virtual call passed by value is an address

`take(obj.Get)`, Get virtual and its result a record of 8 bytes or less: the lowering of an
argument loaded the record only for a direct call, so the callee read the address of the
result. All targets, silent. The C front end was not affected.

Found with it:

- The lists of call kinds in the compiler left out `AN_CLASS_VIRTUAL_CALL`, so a dynamic array
  returned by a virtual class method was not known to be one: `take(c.Arr)` was refused, and
  passed to a `const` parameter of the program itself it was never freed.
- `take(obj[2])` with a default property whose type is a fixed array was refused.

In v458 and before. Found 2027-01-01 by random programs (classes, interfaces, generics,
properties) compared with fpc. Tests: `test/test_small_records_from_every_kind_of_call_by_value.pas`,
`test/test_arrays_and_records_from_virtual_class_methods.pas`,
`test/test_default_properties_that_give_arrays.pas`.
