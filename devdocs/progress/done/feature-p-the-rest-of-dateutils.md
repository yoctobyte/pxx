---
summary: "DateUtils lacked 68 routines"
type: bug
prio: 45
track: P
---

# DateUtils lacked 68 routines

**Status: fixed 2026-12-24 (dupwt).** Among them DateToISO8601 and its readers, ScanDateTime, the XOfTheY family, the month-week and nth-weekday pairs, Julian, Mac and DOS dates, and the Invalid...Error texts. Test: test/test_dateutils_iso8601_and_the_rest.pas (= fpc). DateToISO8601 of a local time has offset zero: this RTL has no time zones.
