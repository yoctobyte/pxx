---
slug: bug-c-a-packed-bitfield-may-cross-its-unit-in-gcc-and-pxx-moves-it-to-the-next
track: C
prio: 40
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
found-by: pxx2 (GRUB 2.14 census, include/grub/unicode.h)
tags: [cfront, layout, abi, bitfield]
summary: "In a packed struct gcc places a bit-field at the running bit cursor even when it crosses a sizeof(T) boundary. pxx applies the non-packed no-crossing rule and moves it to the next unit. GRUB's struct grub_unicode_compact_range (21+9+5+8+1+3 bits, packed) is 6 bytes in gcc and 7 in pxx. Consistent inside an all-pxx program, but wrong across a gcc/pxx object boundary or for a binary layout."
---

# A packed bit-field may cross its unit in gcc; pxx moves it to the next

Measured 2026-12-04 at 397c8e2cda+, sizeof under gcc 15 and pxx, x86-64:

| `struct { ... } __attribute__((packed))`  | gcc | pxx |
| --- | --- | --- |
| `unsigned a:21, b:9, c:5, d:8, e:1, f:3` (GRUB) | 6 | 7 |
| `unsigned a:30, c:5, d:12` | 6 | 7 |
| `unsigned a:28, c:8, d:9` | 6 | 7 |
| `unsigned a:30, c:5, d:9` | 6 | 6 (same size; c and d at other offsets) |

The values a pxx program reads back are its own, so hosted output agrees
with gcc. The layout does not.

## Where

cparser.inc, ParseCStructInto, the named bit-field arm ("GCC'S MODEL"):
`if (bitPos mod unitBits) + bitWidth > unitBits then bitPos := next unit`.
That is gcc's rule for a non-packed field. With `fieldPacked`, gcc skips it.

## Why it is not a one-liner

The access window is the declared type's width, from a sz-aligned
thisOff, and the no-crossing rule is what guarantees shift + width fits in
it. A crossing packed field (bit 30, width 5) needs bytes 3..4: a window
of the field's own bytes (thisOff = bitPos div 8, 1..5 bytes), and a load
and store of that odd width that never reads past the object. A packed
struct has no tail padding to absorb a wider access.

## The same window reaches past a packed object

In GRUB's 7-byte record, `join_type` sits in a 4-byte window at offset 4,
which covers bytes 4..7, one past the end. Baking that into .data was refused
for the last array element; since 2026-12-04 the bake writes only the bytes
the field's bits occupy (ir.inc). Run-time loads and read-modify-write stores
still use the whole window. The fix for the layout should give the access the
field's own bytes too.

## Fixed 2026-12-05 (claude-dupwt)

cparser.inc ParseCStructInto: a PACKED field that would cross its unit stays
at the bit cursor. Its access window is its own bytes from bitPos div 8,
rounded up to 1/2/4/8 (bfCrossW). A field needing more than 8 bytes (a wide
field at an odd shift) keeps the old advance, and that case is still not
gcc's layout. After the struct closes, any bit-field window reaching past the
struct's end is pulled back to end at it, with the shift raised to match. That
also fixes the over-read of the non-crossing packed case above (join_type).

Test test/c_packed_bitfield_crosses_its_unit.c (row c_pkbfx26, -O0 and -O2):
the four table cases plus a 60-bit field after a char and a crossing field
followed by a char, in static and run-time-written objects. Sizes, raw bytes
and values are identical to gcc, and to gcc -m32 on i386. Before the fix,
sizes were 7 7 7 6 17 6 where gcc gives 6 6 6 6 10 6.
