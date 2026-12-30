---
slug: bug-p-a-copy-of-a-row-of-short-strings-copies-eight-bytes-each
track: P
prio: 70
type: bug
status: done
created: 2026-12-30
summary: "m[1] := m[2] with rows of ShortString or string[20] copied eight bytes per string, silently; a function result of that type given to an open array was laid out in eight-byte steps."
---

# Copying a row of short strings copied eight bytes each

`StaticArraySourceInfo` did not ask for N when the array was a row (`m[i]`, `p^[i]`, `r.f[i]`),
so each string counted as a pointer. `string[7]` is eight bytes, which hid it. The hidden array
that holds a function's result for an open-array parameter had no N either.
On every target, in pin v457 too.

Tests: `test/test_arrays_of_shortstring_by_value.pas`, `test/test_copy_a_row_of_short_strings.pas`,
`test/test_short_string_array_result_as_open_array.pas`, six targets, output from fpc.
