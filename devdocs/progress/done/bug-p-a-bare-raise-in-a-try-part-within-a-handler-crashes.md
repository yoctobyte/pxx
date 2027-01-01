---
summary: "a bare raise in the try part of a try..except inside a handler freed the exception twice"
type: bug
prio: 25
track: P
status: done
---

# A bare `raise` in the try part of a try..except within a handler crashes

Fixed 2027-01-01. Both handlers freed the same exception object, and a later
`raise` crashed. fpc refuses the form ("Re-raise isn't possible there"), and now
pxx does. A bare raise within the inner handler, or after the inner try, is fine.
Tests: test_a_bare_raise_beside_inner_handlers (compared with fpc),
test_a_bare_raise_in_an_inner_try_part_refused.
