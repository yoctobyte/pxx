---
slug: bug-c-packed-enum-is-4-bytes
track: C
prio: 50
type: bug
status: done
created: 2026-12-26
found-by: poke (replaying Linux 6.18 tinyconfig compiles; 48 of 58 files stopped on the _cache_table_type static assert)
tags: [cfront, enum, attributes, linux]
summary: "`enum a { A1, A2 } __attribute__((packed));` and `enum __attribute__((packed)) b {...}` were 4 bytes; gcc makes a packed enum the smallest type that holds its values. Fixed 2026-12-26 (pxx2)."
---

# A packed enum is 4 bytes in pxx and 1 in gcc

The lexer strips `__attribute__((packed))` and flags the next token
(CAttrFlags bit 0). Enums never looked. ParseCEnumBody now reads the flag
from the `enum` keyword to the brace and after the body up to the `;`
(CEnumBodyPacked), and CEnumTypeOfBody picks gcc's type for a packed enum:
unsigned char/short when no value is negative, signed char/short otherwise,
else the usual int or 64-bit type.

Test c_packed_enum_size against gcc: before and after the tag, negative,
too wide for 2 bytes, a typedef, and inside a struct.
