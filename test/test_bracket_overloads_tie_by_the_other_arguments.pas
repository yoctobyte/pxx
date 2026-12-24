{$mode objfpc}{$H+}
type E = (e1, e2); T = class procedure S(const a: array of char; n: Int64); overload; procedure S(const a: array of char; o: E); overload; procedure S(const a: array of string; o: E); overload; end;
procedure T.S(const a: array of char; n: Int64); begin WriteLn('n', n); end;
procedure T.S(const a: array of char; o: E); begin WriteLn('ce', Ord(o)); end;
procedure T.S(const a: array of string; o: E); begin WriteLn('se', Ord(o)); end;
var x: T; i: Integer;
begin x := T.Create; x.S([','], 2); x.S([','], e2); x.S(['ab'], e2); i := 3; x.S([',', 'x'], i); end.
