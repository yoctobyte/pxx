---
summary: "StrToTime('12:30 PM') was refused; DaySpan, HourSpan and the other spans carried half a millisecond too much"
type: bug
prio: 45
track: P
status: done
---
# StrToTime refuses AM and PM

`StrToTime('1:02 pm')`, `StrToDateTime('12-3-2024 1:02 pm')`: now as fpc, with the two texts of the
format settings, in any case.

`HourSpan(a, b)` and the other spans of DateUtils were half a millisecond too long: 30.0000001389
for 30. That belongs to `HoursBetween` and its like only.

Found by random calls compared with fpc, 2027-01-01. Test:
`test_strtotime_with_am_and_pm_and_spans`.
