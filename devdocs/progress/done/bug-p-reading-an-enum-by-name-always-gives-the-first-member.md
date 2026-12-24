---
summary: "Val, Read(f, e), ReadLn(e) and ReadStr into an enum variable parsed a number, so 'green' gave the first member"
type: bug
prio: 55
track: P
---

# Val, Read(f, e), ReadLn(e) and ReadStr into an enum variable parsed a number, so 'green' gave the first member

**Status: fixed 2026-12-24 (dupwt).** strfmt.pas has ValEnum and ReadEnumName next to StrEnum, with the same
`ord:name;` table. Val's code is fpc's (one past the longest shared prefix); a
read of an unknown name is runtime error 106, as in fpc.

From the console only `ReadLn(..., e)` with the enum last; anything else is
refused with a message instead of reading a wrong value.

Test: test_read_enum_by_name.
