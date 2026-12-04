---
slug: bug-c-a-struct-redefinition-in-one-scope-is-silently-ignored
track: C
prio: 35
type: bug
status: done
owner: claude-dupwt
closed: 2026-12-04
created: 2026-11-28
found-by: the Nodisx git recipe (bug-crtl-unistd-h-declares-getopts-struct-option)
---

# C: a struct redefinition in one scope is silently ignored

```c
struct option { int a; };
struct option { void *value; };
int main(void) { struct option o; o.value = 0; return 0; }
```

gcc: `redefinition of 'struct option'`. pxx keeps the first body and says
`no member named 'value'` at the use, far from the cause. With identical
member names and different types, it would compile and lay out the wrong
struct with no diagnostic.

## Why the duplicate is skipped today

There are two guards, ParseCStructInto's and the bare `struct T {...};` path
in the declaration parser. Both skip a body for a record that already has
fields. That is needed for two reasons:
- The C driver reads the token stream more than once (signatures, bodies, the
  crtl-prototype rerun), so a struct's own definition is seen again. Laying it
  out again appended its fields and hung the compiler
  (bug-a-compiler-hang-on-valid-c-programs).
- A host header that pxx falls back to can redefine a struct crtl defines
  (`struct in_addr`), and those builds work today.

## What a fix needs

The fix must tell the same definition seen again from a different one.
- Option one: record where the first body starts (file and line, or a
  hash of its tokens) and refuse only a different body.
- Option two: decide the host-header case separately. It is either
  refused like gcc, or kept, if crtl and the host layout agree.

Measure against the Nodisx recipes and Rainyday before landing: a refusal
there is a regression even where gcc refuses too.

## Fixed (2026-12-04, claude-dupwt): option one

The record now remembers the token index of the body it was laid out from
(UClsBodyTok, set in ParseCStructInto and cleared in AddUClass). Both
duplicate guards call CCheckStructRedef before skipping a second body, and it
compares the two bodies token by token:
- the same text (the driver re-reading the stream, or a C23-compatible
  redefinition, which gcc 15 accepts) is skipped as before;
- a different body is refused like gcc: `redefinition of 'struct option'
  (line 1 defines it with a different body)`, at the second definition;
- a body from pxx's own crtl (CDeclIsFromCrtl on either side) is exempt, so
  a host header that redefines a crtl struct (`struct in_addr`) still builds
  with crtl's layout, silently, as before.

An inner-scope struct with the same tag is a new record and is not affected.
Unions take the same path.

Tests: c_srdsame26 (test/c_struct_redefinition_same_body.c: an identical
redefinition, nested, an inner-scope tag, anonymous typedefs, a union; output
matches gcc) and c_srdref26 (test/c_struct_redefinition_refused.c: the ticket's
repro must be refused).

### Follow-up the same day: two library headers are exempt too

Measured on the systemd 259 census tail. Two more cases built before and
must keep building:
- A body that is the same text, with a keyword that carries its text in one
  copy and not in the other (a macro-copied token). Text is now compared
  only when both tokens have it. `struct timeval` from crtl's sys/time.h hit
  this.
- crtl's `struct timespec` (time.h) and the host's
  /usr/include/bits/types/struct_timespec.h. Both are library headers, and
  pxx is mixing the two libcs' headers, which builds with the first layout.
  CLibRange* (defs.inc) records at each line marker whether tokens come
  from crtl/include or a host system root, in every build. When both bodies
  are library tokens, the check stays silent. A body in the program's own
  code is still refused.

The error now names the first differing tokens when both carry text.
