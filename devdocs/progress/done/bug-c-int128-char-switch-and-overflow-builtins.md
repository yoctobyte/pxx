---
summary: "C: a plain char became an unsigned __int128, switch on an __int128 tested 64 bits, __builtin_*_overflow missed 128-bit overflow, and __int128 bit-fields read wrong bits"
type: bug
prio: 60
track: C
status: done
---
# Four silent __int128 faults

All in v458. Found by comparing every operator and conversion with gcc.

- `char c = -5; __int128 v = c;` was 251 on x86-64 (and with -fsigned-char on aarch64). TypeSignedToI128 is the one answer.
- `switch (v)` used the low 64 bits. It now selects an ordinal by comparing the whole value with each label; `case A ... B`
  works, also with a minus sign or a bare literal before the dots.
- `__builtin_{add,sub,mul}_overflow` and `_p` with a 128-bit operand or result: helper __pxx_ovf16.
- A bit-field of type __int128 is refused (`feature-c-int128-what-is-left`).
- On aarch64 an __int128 in a variadic tail was refused; it travels now, and va_arg reads it.

Tests: `c_int128_switch_and_overflow`, `c_int128_from_plain_char`, `c_int128_variadic`.
