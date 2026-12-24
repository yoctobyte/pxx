{$mode objfpc}{$H+}
type TR = record a: Byte; c: Char; s: string; m: array[1..3] of string; w: Word; end;
var d: TR = (a: 1; c: '.'; s: 'x'; m: ('p', 'q', 'r'); w: 50);
  c: Char absolute d.c; s: string absolute d.s; m: array[1..3] of string absolute d.m; w: Word absolute d.w;
procedure P; var l: TR; lc: Char absolute l.c; begin l.c := 'z'; WriteLn(lc); lc := 'y'; WriteLn(l.c); end;
begin
  WriteLn(c, s, m[2], w); d.c := ','; s := 'changed'; m[3] := 'zz'; Inc(w); WriteLn(c, d.s, d.m[3], d.w); P; s := s + '!'; WriteLn(d.s, Length(m));
end.
