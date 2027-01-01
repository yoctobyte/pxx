---
summary: "a hidden packed-record temporary kept 1 to 3 bytes of stack garbage; releasing the string in them crashed"
type: bug
prio: 75
track: P
status: done
---
# The last bytes of a packed record temporary are not cleared

`a := F(G)` with a packed record of 9 or 18 bytes ending in a string: the
entry code cleared whole words only, on x86-64, aarch64 and arm32. On the last two a
record temporary over 4 KB (32 KB) also got a wrong store address.

Fixed 2027-01-01. Test: `test/test_packed_record_temporaries.pas` (compared with fpc).
