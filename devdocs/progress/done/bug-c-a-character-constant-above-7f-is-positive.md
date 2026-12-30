---
prio: 75
type: bug
status: done
---

# C, x86: `'\xff'` was 255, so `*p == '\xff'` was never true

Fixed 2026-12-30; there since the first C lexer. A character constant is a
char converted to int, so on x86-64 and i386, where plain char is signed,
'\x80' and up are negative. pxx gave the byte's value: no char ever equalled
such a constant, in a comparison, a switch or a struct member, and
`#if '\xff' < 0` was false. The lexer and the #if evaluator ask
CPlainCharSigned now. L'', u'', U'' and u8'' stay as they are, and so do the
targets with an unsigned char and -funsigned-char (Linux).

Test: test/c_a_character_constant_has_the_sign_of_char.c.
