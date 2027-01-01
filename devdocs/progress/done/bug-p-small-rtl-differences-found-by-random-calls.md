---
summary: "HexStr/OctStr/BinStr of a negative 32-bit integer, IncMonth across 1899-12-30, StuffString, RPosEx, AnsiProperCase, ExcludeTrailingPathDelimiter and ffExponent differed from fpc"
type: bug
prio: 45
track: P
status: done
---
# Small RTL differences found by random calls

Random calls of about 130 RTL functions, compared with fpc 3.2.2 (2027-01-01):

- `HexStr(i, 10)`, `OctStr`, `BinStr` of a negative LongInt have 32 bits, 00FFFFFFFB; here 64.
- `IncMonth(1.5, -3)` was a day late: before 1899-12-30 the time of day runs the other way.
- `StuffString` with a negative length, `RPosEx` from behind the end, `AnsiProperCase` with
  letters among the delimiters, `ExcludeTrailingPathDelimiter('/')`.
- `FloatToStrF(.., ffExponent, .., Digits)` writes at most 4 exponent digits.

Left as they are: `IsWild('b', '*.*')` is True in fpc, `DayOfTheYear` of dates before 1900 is one
less there, `IntPower(0, -2)` raises, relative names in `ExtractRelativePath`.

Tests: `test_rtl_strings_and_dates_as_fpc`, `test_hexstr_of_narrow_integers`.
