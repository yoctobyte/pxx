---
summary: "LowerCase(c) gave an AnsiString, so Ord(LowerCase(c)) was an address; without SysUtils LowerCase did not exist"
type: bug
prio: 50
track: P
---

# LowerCase(c) gave an AnsiString, so Ord(LowerCase(c)) was an address; without SysUtils LowerCase did not exist

**Status: fixed 2026-12-24 (dupwt).** System's LowerCase now works like UpCase, for a Char and for a string, and SysUtils has the Char overload. test_lowercase_of_a_char_without_sysutils.
