---
summary: "bitpacked record: ordinal fields share bytes, laid out as fpc does"
type: feature
prio: 45
track: P
---

# Bitpacked records

**Status: done 2026-12-25 (dupwt).** `bitpacked record` was `unknown type`. Its
ordinal fields take the bits their range needs, one after the other from the
lowest bit up; other fields and variant branches start on a byte; the size is
not padded. Same bytes as fpc 3.2.2.

The accesses are the C bit-field ones (UFldBitWidth/Shift/Bytes), a masked
read-modify-write of a unit of 1, 2, 4 or 8 bytes (PlaceBitField). UFldBitPas
says the field is Pascal's and whether its type has negative values.

Refused by name, as in fpc: the address of such a field (`@r.f`, var and
untyped arguments, Read).

Refused although fpc takes them:
- a field that would span more than 8 bytes (a QWord starting inside a byte);
- `bitpacked array`: feature-p-bitpacked-arrays.

Known limit: a field that touches all 3 bytes of a 3-byte record (or crosses
from the first into the last of 5, 6 or 7) is accessed by a unit that reaches
past the record. The bytes behind it are written back unchanged, which only
another thread writing them at that moment could notice.
