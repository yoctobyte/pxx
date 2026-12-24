---
summary: "SysUtils had no TFormatSettings and no FormatFloat, and FloatToStr ignored DecimalSeparator"
type: bug
prio: 55
track: P
---

# SysUtils had no TFormatSettings and no FormatFloat, and FloatToStr ignored DecimalSeparator

**Status: fixed 2026-12-24 (dupwt).** Every formatting and parsing routine has a TFormatSettings overload; the settings are passed down, not swapped into globals, so threads do not disturb each other. DecimalSeparator and the others are the fields of DefaultFormatSettings (`absolute`); the pinned compiler, which lacks that, gets separate variables. test_format_settings_and_formatfloat.
