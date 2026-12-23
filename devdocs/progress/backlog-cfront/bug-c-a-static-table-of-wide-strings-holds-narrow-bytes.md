---
title: "C: a file-scope or static table of wide string pointers holds narrow bytes"
status: open
area: c-frontend
created: 2026-12-23
prio: 65
---

    static const wchar_t *const h[] = { L"q", L"", L"\x1f600\x41" };
    static const unsigned short *u = u"xyz";

h[0][0] is 9ff00071 (gcc: 71) and u[2] is 5045 (gcc: 7a): the pointers go to
the literal's UTF-8 bytes. Silent. A struct member (`{ L"ab", 3 }`) is right,
and so are literals inside functions.

The tkString arm of the C primary builds the unit array only with a function to
hold its temporary (CurProc >= 0, CParseWideStringLit), and falls back to the
narrow literal at file scope. The pointer-table paths read the string token
themselves. Repro: test program in this ticket; the C++ front end is not
affected since it emits arrays of its own.
