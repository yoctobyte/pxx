---
summary: "DateUtils: the between, span, inc, recode, start/end, week and Unix time routines"
type: bug
prio: 35
track: B
---

# DateUtils: the between, span, inc, recode, start/end, week and Unix time routines

**Status: fixed 2026-12-24 (dupwt).** The unit held YearOf..SecondOf and EncodeDateTime only. About 90 routines added;
EncodeDateTime is right before 1899-12-30. Not included: ISO 8601 parsing, the
month-week and nth-day families, Mac and DOS time, and the local time variants
(this RTL runs on UTC).

Test: test_dateutils_against_fpc.
