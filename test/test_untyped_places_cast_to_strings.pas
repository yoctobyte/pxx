{ SetLength, Str, Insert, FillChar and element stores through string(x) and TS(p^). }
{$mode objfpc}{$H+}
{ an untyped parameter or p^ cast to a string is the variable itself }
type TS = string[10]; TA = array of Integer; PShort = ^TS;
procedure Str1(var x; p: Pointer);
begin
  SetLength(string(x), 3); WriteLn(string(x), ' ', Length(string(p^)));
  string(x)[1] := 'Z'; string(p^)[2] := 'Y'; WriteLn(string(p^));
  FillChar(string(x)[1], 2, 'q'); WriteLn(string(p^));
  Move(string(x)[3], string(p^)[1], 1); WriteLn(string(p^));
  string(p^) := string(x) + '!'; WriteLn(string(x));
  Str(12, string(x)); WriteLn(string(p^));
end;
procedure Short(var x; p: Pointer);
begin
  SetLength(TS(x), 4); WriteLn(TS(p^)); SetLength(TS(p^), 3); WriteLn(TS(x));
  Insert('xx', TS(x), 1); Delete(TS(p^), 2, 2); WriteLn(TS(x));
  TS(x) := TS(x) + 'er'; WriteLn(TS(p^), Length(TS(x)));
  Str(7, TS(p^)); WriteLn(TS(x)); PShort(@x)^ := 'end'; WriteLn(TS(p^));
end;
procedure Arr(var x; p: Pointer);
begin SetLength(TA(x), 2); TA(p^)[1] := 9; SetLength(TA(p^), 4); WriteLn(Length(TA(x)), TA(x)[1], TA(x)[3]); end;
var s, t: string; h: TS; a, b: TA;
begin
  s := 'abcdef'; UniqueString(s); t := s; Str1(s, @s); WriteLn(s, ' ', t);
  s := 'literal'; t := s; FillChar(s[1], 2, 'k'); Str1(s, @s); WriteLn(s, ' ', t);
  h := 'shorty'; Short(h, @h); WriteLn(h);
  SetLength(a, 3); a[1] := 5; b := a; Arr(a, @a); WriteLn(Length(a), Length(b), a[1], b[1]);
end.
