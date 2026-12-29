{ one string for an array of AnsiString (fpc takes no literal here); typeinfo+ }
{$mode objfpc}{$H+}{$typeinfo+}
procedure P(const a: array of AnsiString);
var i: Integer;
begin
  Write(Length(a), ':');
  for i := 0 to High(a) do Write(' ', a[i]);
  WriteLn;
end;
var s: AnsiString; t: ShortString; u: string[5];
begin
  s := 'var'; t := 'short'; u := 'five';
  P('abc'); P(s); P(t); P(u); P(['x', 'y']);
end.
