---
slug: bug-c-initialiser-ranges-of-structs-and-repeated-initialisers
track: C
prio: 55
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "C initialisers: struct ranges refused, a repeated initialiser kept old values, flexible strings lost"
---

# C initialisers: struct ranges refused, a repeated initialiser kept old values, flexible strings lost

Found with a set of small programs compared with gcc:

- `[0 ... 4] = {.a = 1}` over an array of structs was refused, and
  `[0 ... 1].v = 4` too; ranges now go through the same element fill as others.
- an aggregate initialised a second time by a brace or a string (`[2] = {.b = 5}`
  after a range, `.e = {..}, .e = {.b = 9}`, another member of a union) kept the
  values of the first; C says nothing of the first is left. Silent.
- `struct f { int n; char d[]; } g = {3, "abc"}` had an empty d (also in a
  braced string), and a block-scope static had no room for its flexible member.
  Silent.
- a local array of 2+ dimensions had its own reader without ranges and without
  the reset; it uses the shared walker now.
