---
owner: claude-dupwt
status: done
created: 2026-12-22
area: cfront
summary: "&v of a VLA gave the address of the hidden pointer v is lowered to, not the array; memset (&v, 0, sizeof v) wrote over the frame"
---

# The address of a VLA is its hidden pointer slot

Found while looking at feature-c-an-over-aligned-local-is-not-aligned (a VLA
style pointer was one way to put an over-aligned local).

A local VLA `char v[n]` is lowered to a pointer `v = alloca (n)` plus
`$vlasz$v`. `&v` took AN_ADDR of that pointer, so `(char *) &v == v` was 0
(gcc 1), and `memset (&v, 'a', sizeof v)` wrote the pointer slot and its
neighbours: the program crashed.

Fixed (claude-dupwt, 2026-12-22): the unary `&` arm yields the pointer's
value for an identifier that has a `$vlasz$` companion. The value is right.
The type is the element pointer, not a pointer to the array, so
`(&v) + 1` still steps one element (rare, not fixed).

Row: test/c_the_address_of_a_vla_is_its_storage.c (c_vlaaddr26, against gcc).
