---
title: "C: a file-scope or static table of wide string pointers holds narrow bytes"
status: done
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

## Fixed 2026-12-23, and what else was wrong

A wide literal is now constant data in its own units, aligned to 4, laid down
by InternCStr like a narrow one (CWideLitSpan, CParseWideStringLit). One
decoder (CStrReadUnits) serves values, pointers, tables, rows of 2-D arrays and
array members of structs. The same work found:

- A literal used inside a function was an array on the FRAME: `return L"abc";`
  returned a pointer into a dead frame. In an object file so did the wide
  strings of a file-scope table of structs, filled by the start-up routine.
- `wchar_t a[2][4] = { L"ab", L"xyz" }`, a wchar_t array member of a struct and
  `wchar_t a[] = { L"x" }` held addresses or nothing; a global `wchar_t a[] =
  L"\u00e9"` held UTF-8 bytes and was sized by them.
- `const char *o = "offset" + 3;` at file scope dropped the `+ 3`, in a table too.
- crtl's printf read %ls and %lc as %s and %c, printing one letter. Now
  converted by the locale, -1 and EILSEQ when it cannot be; %S and %C too. A
  null %.3s prints nothing, as glibc.

Rows c_wide_literals_static, _forms, _lifetime (and as an object linked by
gcc), c_string_literal_plus_offset, c_crtl_printf_wide.
