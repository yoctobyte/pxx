---
slug: bug-p-cdecl-methods-and-const-records-are-not-c
track: P
prio: 45
type: bug
status: backlog
created: 2026-12-30
summary: "A cdecl METHOD is called with pxx's convention above its body, crashes with a record parameter, and @TObj.StaticMethod is refused for a cdecl type; a `const` record of a cdecl routine goes by address where fpc passes the value."
---

# cdecl methods, and const records

Three things left after plain cdecl routines were made to follow C:

- `cdecl` on a method is read at the body only. A call above it passes a Double wrongly, and a
  static method declared cdecl is refused as a cdecl callback ("uses the Pascal convention").
- A cdecl method with a record parameter crashes on x86-64, i386 and aarch64.
- `procedure P(const r: TRec); cdecl; external` passes the address; fpc passes the record's
  value (`constref` is the address). The two share a flag in the parameter table.

Marking the declaration is the fix for the first two; interface methods, overrides that leave
the directive out, and QueryInterface in classes.pas have to agree.
