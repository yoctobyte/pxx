---
slug: bug-p-conversions-between-scalar-types-that-differ-from-fpc
track: P
prio: 80
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "sized booleans, WideChar codes, casts to short strings, LongInt(aSingle)"
---

# Conversions between scalar types that differ from fpc

From the same matrix, all but the refusals silent:

- `b := lb` with a LongBool stored its low byte (Ord 255; FALSE for 256); a
  sized boolean was refused for a Boolean parameter; between two widths the
  bits were copied, fpc converts the truth value.
- `#1234` was cut to `#210`. It is a WideChar constant now, in expressions,
  constants and case labels, and its UTF-8 inside a longer literal.
- A WideChar argument for a ShortString parameter crashed, and so did
  AnsiString(w) and String(w).
- ShortString(x) was refused; through an alias the cast printed an address.
- LongInt(s) of a Single variable was 0, fpc reads its bits.

Left: LongInt of a real CONSTANT, Currency's scaled bits, and
`ShortString(s)[2] := 'x'` as a statement (refused; through an alias it works).

Tests: test_sized_boolean_conversions, test_text_conversions_to_short_strings,
test_short_string_alias_casts, test_character_to_string_casts,
test_wide_character_codes.
