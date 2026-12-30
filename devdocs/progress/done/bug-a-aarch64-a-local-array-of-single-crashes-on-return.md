---
slug: bug-a-aarch64-a-local-array-of-single-crashes-on-return
track: A
prio: 75
type: bug
status: done
created: 2026-12-30
summary: "On aarch64 every routine with a local array of Single crashed when it returned: its handle was loaded as a Single and converted to a Double."
---

# aarch64: a local array of Single crashed on return

`EmitLoadVarA64` loads a dynamic array's handle at pointer width, but kept the element's kind,
so for Single it loaded four bytes and converted them; the release at the end of the routine
then followed that as a pointer. `EmitStoreVarA64` had the same gap. In pin v457 too.
Other targets and other element types were right.

Test: `test/test_local_arrays_of_single.pas`, six targets, output from fpc.
