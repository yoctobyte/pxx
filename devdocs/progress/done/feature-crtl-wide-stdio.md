---
summary: "swprintf, wprintf, wcstol, fgetws and 40 more functions of <wchar.h> were missing"
type: feature
prio: 50
track: C
---

# swprintf, wprintf, wcstol, fgetws and 40 more functions of <wchar.h> were missing

**Status: done 2026-12-29 (dupwt).** In src/wchar_io.c, apart from wchar.c, so that a program which only wants wcslen does not carry them; pulled by name through wchar_io.h. Width and precision of wide printf count characters. Streams have no orientation: wide and byte output may be mixed. In wide scanf %n and a width count bytes, which differs outside ASCII only. wctrans and towctrans too.
