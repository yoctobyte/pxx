---
summary: "TBytes, GUID texts, file handles, WrapText, SysErrorMessage and some 100 more SysUtils names were missing"
type: bug
prio: 55
track: P
---

# TBytes, GUID texts, file handles, WrapText, SysErrorMessage and some 100 more SysUtils names were missing

**Status: fixed 2026-12-24 (dupwt).** Compared with FPC 3.2.2 in test_sysutils_files_guids_paths and test_sysutils_time_pchar_scanf. EncodeDate and EncodeTime now raise EConvertError on an impossible date. The rarer exception classes and the error texts are left out on ESP, where they cost RAM. Still missing: the type helpers for numbers, TStringBuilder, TEncoding, the locks.
