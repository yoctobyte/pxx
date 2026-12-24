---
track: P
prio: 40
type: bug
blocked-by: []
summary: "In a method, reading a field named `eof` calls the builtin Eof(Input), which reads stdin. FPC reads the field. A store to the field works."
---

# A field named eof loses to the builtin in a method

```pascal
program p;
type
  T = class
  public
    eof: Boolean;
    procedure M;
  end;
procedure T.M;
begin
  eof := True;
  if eof then WriteLn('field') else WriteLn('builtin');
end;
var a: T;
begin
  a := T.Create; a.M; a.Free;
end.
```

`echo x | ./p` prints `builtin`; FPC prints `field`. Without input on stdin the
program waits. The assignment does reach the field. Fields named
`eoln` and `length` are read correctly.

Found in `lib/rtl/zlib.pas` (TZDecompress.eof), which says `Self.eof`.

**Fixed 2026-12-24 (dupwt)**, see bug-p-a-builtin-writes-the-global-instead-of-the-field-of-the-same-name.
Test: test_field_hides_a_builtin_of_the_same_name.
