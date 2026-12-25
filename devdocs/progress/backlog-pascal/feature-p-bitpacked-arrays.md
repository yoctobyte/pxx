---
summary: "bitpacked array[0..15] of Boolean: elements share bytes"
type: feature
prio: 25
track: P
---

# Bitpacked arrays

`bitpacked array[0..15] of Boolean` is refused by name (RefuseBitPackedArray);
fpc stores it in 2 bytes. Records are done (feature-p-bitpacked-records).

An element is at bit `i * width`, so the shift is a run-time value: AN_INDEX
needs its own read and store arms beside the bit-field ones, the element
stride in bytes has no meaning for such an array (SizeOf, copies, High), and
constants must be baked bit by bit.
