---
slug: bug-c-printf-alternative-octal-ignores-the-zero-flag
track: C
prio: 25
type: bug
status: done
created: 2026-12-30
summary: "crtl printf: # on %o was done as a precision, which switched the 0 flag off; %#.0o of 0 printed nothing."
---

# printf("%#010o") padded with spaces

`#` on `%o` was implemented by raising the precision, and a precision switches the `0` flag
off: `%#010o` of 0150250 printed `[   0150250]` where glibc prints `[0000150250]`. Without a
precision the zero is a prefix now. `%#.0o` of 0 prints `0`.

Found by a random program (seed 30002). Test: `test/c_printf_alternative_octal.c`.
