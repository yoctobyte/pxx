---
slug: bug-p-a-routine-named-default-is-refused
track: P
prio: 15
type: bug
blocked-by: []
created: 2026-12-23
owner: unassigned
summary: "`function Default(a: Integer): Integer` fails with `expected name`: the lexer makes Default a keyword token (tkDefault) for the property modifier. fpc 3.2.2 accepts it. The one builtin routine name of 101 that a program still cannot declare."
status: backlog
---

# A routine named Default is refused

    program t;
    function Default(a: Integer): Integer;
    begin Result := a; end;
    begin WriteLn(Default(4)); end.

fpc prints 4; pxx stops at line 2 with `expected name`. The declaration has to
accept tkDefault as a name, and the tkDefault arms of the expression and
statement parsers have to look for the program's routine first.

**Status: fixed 2026-12-25 (dupwt).** `Default` can name a method or a routine; the intrinsic gives way to it.
