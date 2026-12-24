---
summary: "`inherited CreateFmt(s, [c])` passed garbage: the brackets were read as a set"
type: bug
prio: 65
track: P
---

# `inherited CreateFmt(s, [c])` passed garbage: the brackets were read as a set

**Status: fixed 2026-12-24 (dupwt).** Every other call form knew `[..]` for an open array or `array of const`; the
inherited one did not (TryParseBracketArgForSlot).

Test: test_formatdatetime_letters_and_inherited_brackets.
