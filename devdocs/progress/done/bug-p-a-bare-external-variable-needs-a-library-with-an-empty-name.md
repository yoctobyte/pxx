---
type: bug
status: done
prio: 30
---

`var o: Pointer; external name 'stdout';` wrote a DT_NEEDED entry with an empty
name. glibc ignores it, but other loaders and tools need not.

Fix: the writers of DT_NEEDED and the export plan (elfwriter.inc) skip an import without a
library. The symbol is looked up in what the program loads; a name nothing
defines still stops the program at start.

Tests: the cimp rows of test-emit-obj, test/test_a_bare_external_variable.pas.
The same change updates three stale rows: `external` variables in an executable,
`class threadvar` in a record (legal and per thread, as fpc) and _Complex
arithmetic (legal, as gcc).
