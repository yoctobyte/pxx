---
slug: bug-a-a-short-string-array-in-a-record-is-written-out-of-place-on-arm32
track: A
prio: 80
type: bug
status: done
created: 2026-12-30
summary: "arm32 and xtensa, since 85c4d21f64 (2026-12-30): assigning to an element of an array of string[N] in a record wrote the characters 7 bytes too far, over the next element or field."
---

# A string[N] element of a record's array is written out of place

`r.names[2] := 'two'` put the length at the element and the characters 8 bytes after it, where
one byte is right. The packed-record fix of the same morning marks such an address as possibly
misaligned with an extra node, and that node said "pointer": the string's kind, which tells the
width of the length, was lost and the 8-byte kind was assumed. The mark keeps the kind now.

Only arm32 and xtensa use the mark. Never in a pin.

Test: `test/test_short_string_elements_in_a_record.pas`, six targets, byte dumps against fpc.
