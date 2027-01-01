---
prio: 15
type: bug
status: backlog
---
# C: a packed bit-field that spans nine bytes is moved to the next unit

`struct { int p; unsigned a:5; unsigned char b:2; unsigned long long c:60; }
__attribute__((packed))` is 13 bytes in gcc and 16 in pxx, on every target. `c`
starts at bit 7 of a byte and is 60 bits wide, so it touches nine bytes; an
access window is at most eight, and ParseCStructInto then keeps the non-packed
rule (cparser.inc, bfCrossW = 0). Programs built by pxx alone agree with
themselves; the layout is wrong for data shared with gcc-built code or files.
Only fields wider than 57 bits at an odd position are affected.

Needs a load and a store of a field in two parts. The rest of
bug-c-a-packed-bitfield-may-cross-its-unit-in-gcc-and-pxx-moves-it-to-the-next.

2027-01-01: the compiler now warns about such a field, naming it, so the
different layout is no longer silent. Test: c_packed_bit_field_of_nine_bytes_warns.c.
