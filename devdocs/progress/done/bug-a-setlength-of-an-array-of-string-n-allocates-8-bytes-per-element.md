---
summary: "SetLength of an `array of string[N]` allocated 8 bytes per element on x86-64"
type: bug
prio: 80
track: A
---

# SetLength of an `array of string[N]` allocated 8 bytes per element on x86-64

**Status: fixed 2026-12-24 (dupwt).** Silent heap corruption in the plainest spelling: `var d: array of string[10];
SetLength(d, 3)` allocated 24 bytes for 33 bytes of elements. x86-64's inline
resize asked the element's kind; the index path and every other target used N.

The same capacity was missing for a function result (`function F: TArr`), an
array behind a pointer, and the temporaries of Copy, Concat, Insert, `for..in`
and open array arguments. `q^` as a whole value was taken for one string. Insert
of a string into such an array crashed.

Tests: test_setlength_allocates_whole_string_n_elements,
test_dynamic_array_of_string_n_every_spelling.
