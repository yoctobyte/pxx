{$mode objfpc}{$H+}
type TS = string[5]; TA = array of TS;
procedure P(const a: array of TS); var i: Integer; begin for i := 0 to High(a) do Write(a[i], Length(a[i]), ' '); WriteLn; end;
procedure Q(a: TA); begin P(a); end;
procedure S(const a: array of ShortString); var i: Integer; begin for i := 0 to High(a) do Write(a[i], Length(a[i]), ' '); WriteLn; end;
var a, b: TA; i: Integer; x: string; f: array[0..1] of TS;
begin
  x := 'longer than'; P(['a', 'bcd', '']); P([x, 'q']); S([x, 'q', 'zz']); a := ['one', x, 'three']; P(a); a := TA.Create('k', x); P(a); b := Copy(a, 1, 1); P(b); a := Concat(a, b); P(a); Insert(['ins'], a, 1); P(a); Delete(a, 0, 1); P(a);
  f[0] := 'f'; f[1] := x; P(f); Q(a); Q(['z', x]); SetLength(a, 6); a[5] := x; WriteLn(a[5], a[4], a[5][5]); for i := 0 to High(a) do a[i] := Chr(65 + i); P(a); b := a; b[0] := 'chg'; WriteLn(a[0]);
end.
