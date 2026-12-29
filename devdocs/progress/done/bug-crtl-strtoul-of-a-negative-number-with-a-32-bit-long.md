---
summary: "`strtoul` of `-7` was ULONG_MAX with ERANGE where long has 32 bits"
type: bug
prio: 50
track: C
---

# `strtoul` of `-7` was ULONG_MAX with ERANGE where long has 32 bits

**Status: done 2026-12-29 (dupwt).** The 64-bit callee negated and the result was clamped. One parser gives the magnitude and each function applies sign and range in its own type. A base of 1, 37 or below 0 is EINVAL, and vertical tab, form feed and carriage return are white space.
