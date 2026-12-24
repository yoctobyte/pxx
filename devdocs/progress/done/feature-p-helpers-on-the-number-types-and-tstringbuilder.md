---
summary: "SysUtils lacked the number helpers, TStringBuilder and most of the string helper"
type: bug
prio: 50
track: P
---

# SysUtils lacked the number helpers, TStringBuilder and most of the string helper

**Status: fixed 2026-12-24 (dupwt).** Added TByteHelper to TQWordHelper, TSingleHelper, TDoubleHelper, TBooleanHelper, about 45 string helper methods, TStringSplitOptions, TUseBoolStrs, TryStrToBool and TStringBuilder. Test: test/test_number_and_string_helpers.pas (= fpc). TEncoding is still missing.
