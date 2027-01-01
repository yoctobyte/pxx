---
summary: "crtl printf: %.600a wrote past a stack buffer and crashed, %f stopped at 200 decimals, %e and %g at 120 digits; two threads printing floats mixed their digits"
type: bug
prio: 65
track: C
status: done
---
# printf of a float with a long precision, and in threads

- The float converters wrote into 560 bytes. `%a` had no limit and ran past them (segfault at
  `%.1200a`); `%f`, `%e` and `%g` were cut without a word, so the text and the returned length
  were wrong. The buffer grows with the precision now.
- Their 1.5 KB work area was `static`: two threads in printf at the same time got each other's
  digits. It is on the stack now, except on ESP, where a task has no room for it.
- `%F`, `%E` and `%G` of an infinity or NaN are upper case.

Found by comparing crtl with glibc, 2027-01-01. Tests: `c_printf_long_precision`,
`c_printf_floats_in_threads`, `c_printf_argument_numbers`.
