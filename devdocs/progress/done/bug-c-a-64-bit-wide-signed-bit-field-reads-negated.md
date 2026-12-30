---
slug: bug-c-a-64-bit-wide-signed-bit-field-reads-negated
track: C
prio: 45
type: bug
status: done
created: 2026-12-30
summary: "long long f : 64 returned -f on every target."
---

# A signed bit-field of 64 bits read back negated

`struct { short a : 13; long long f : 64; }`: `f` holding -77 read as 77. The read extends the
sign with `(v xor s) - s`; for 64 bits the mask is -1, so `s` came out as -1 instead of the
top bit, which negates. A field that fills its unit needs no extension.

Found by a random program (seed 20006). Test: `test/c_bit_fields_of_64_bits.c`.
