---
summary: "crtl mktime and timegm with tm_mon outside 0..11 (tm_mon -= 5 in January, tm_mon += 12) gave a date in the year 2351942 or days off"
type: bug
prio: 70
track: C
status: done
---
# mktime does not normalise the month

The month went unchecked into the day count, as an unsigned number: a negative one gave a far
future date, one above 11 a date some days off. It moves the year now, as in glibc. Days, hours,
minutes and seconds out of range were right already.

With it: the regular expressions `a{,2}` and `a{,}` are accepted as `{0,2}` and `*`, as GNU does.

Found by comparing crtl with glibc, 2027-01-01. Test: `c_mktime_normalises_and_regex_counts`.
