---
prio: 50
type: bug
status: done
---

# C: a plain char bit-field read unsigned

Found and fixed 2026-12-30; old, also in pin v457. Silent. Compared with gcc.

`char c : 4` holding -3 read back 13 on x86-64 and i386, where plain char is
signed. It follows plain char (and -funsigned-char) now.

Test: test/c_plain_char_bitfields_are_signed.c
