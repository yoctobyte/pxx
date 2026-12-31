---
slug: bug-c-aarch64-a-struct-on-the-stack-loses-its-last-bytes
track: C
prio: 60
type: bug
status: done
created: 2027-01-01
summary: "aarch64: a struct of 1-3, 5-7, 9-11 or 13-15 bytes passed on the stack lost the bytes past its last whole word."
---

# aarch64: a small struct on the stack lost its last bytes

`struct { char c[4]; short s; }` as an argument past the eighth register: caller and callee both
copied whole doublewords and then one 4-byte word, so `s` was never copied. In registers it was
right. Both now copy the rest by 4, 2 and 1 bytes.

Found by random signatures against clang. Test: `odd` in test/c_objects_vector_values.
