---
slug: bug-p-an-array-of-short-strings-behind-a-pointer-in-a-record-is-read-at-the-wrong-place
track: P
prio: 75
type: bug
status: done
created: 2027-01-01
summary: "r.p^[1], p: ^array of string[N] in a record or array: read blanks, wrote past the array (v458 too)"
---

# Arrays of string[N] behind a pointer that is no plain variable

Fixed 2027-01-01. `r.p^[i]` and `a[1]^[i]` stepped by the default capacity, 264 bytes, instead of
the size of string[N]: reads gave blanks and stores landed outside the array,
uncut. Only a plain pointer variable was right. FrozenStrElemCapOf now asks the
pointed-at type. Also: `f()[2]` of an array of string[N] could print nothing.
Test: test_short_strings_and_rows_behind_pointers.
