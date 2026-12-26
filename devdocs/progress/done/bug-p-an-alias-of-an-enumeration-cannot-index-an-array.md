---
summary: "type TK = TColor; array[TK] of Integer was refused; array[TN] with TN = 3..5 became 0..255"
type: bug
prio: 60
track: P
---

# type TK = TColor; array[TK] of Integer was refused; array[TN] with TN = 3..5 became 0..255

**Status: fixed 2026-12-25 (dupwt).** ParseArrayDimBounds asked the storage kind for the bounds. It now takes the enumeration of an alias and the declared bounds of a subrange. TGS.TK.kB through a class works where TK is an enumeration or another name of one.
