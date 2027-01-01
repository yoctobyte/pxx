---
summary: "crtl printf of %2$s %1$d printed the directives themselves; translated messages use this form"
type: bug
prio: 50
track: C
status: done
---
# printf ignores argument numbers

`printf("%2$s %1$d", 5, "x")` printed `%$s %$d`. A first pass over the format notes the type of
each numbered argument, they are fetched in order, and a second pass prints them
(`__crtl_pformat`, stdio.c). `*1$` for width and precision works too; 64 arguments at most.
scanf and the wide functions do not take numbers yet.

Found by comparing crtl with glibc, 2027-01-01. Test: `c_printf_argument_numbers`.
