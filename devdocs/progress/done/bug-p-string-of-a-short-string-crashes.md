---
summary: "string(ss) with ss a ShortString or string[N], or a function giving one, crashed or ran out of memory: the address was taken for a string handle"
type: bug
prio: 90
track: P
status: done
---
# string(ss) of a short string crashes

`s := string(ss)`, `s := 'x' + string(ss)` and `copy(string(f7(t)), 3, 4)`, with `ss: string[7]`
and `f7` returning one, ended in a crash, "out of memory" or garbage, on every target.
`s := ss` and `AnsiString(ss)` were right. The keyword cast passed the short string's address on
as if it were the handle of a managed string. It now makes a string of it first.

In v458 and before. Found by random string programs compared with fpc, 2027-01-01. Test:
`test_string_cast_of_a_short_string`.

With it: `PChar(string(c))`, c a Char, was refused as a cast of a Char. Test:
`test_pchar_of_a_string_cast`.
