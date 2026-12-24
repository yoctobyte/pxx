{$mode objfpc}{$H+}{$modeswitch arrayoperators}
type TS = string[5]; TA = array of TS; TAA = array of TA; TShA = array of ShortString;
  TR = record a: TA; end;
procedure P(const a: array of TS); var i: Integer; begin for i := 0 to High(a) do Write(a[i], Length(a[i]), ' '); WriteLn; end;
procedure P2(const a: array of TA); var i: Integer; begin for i := 0 to High(a) do P(a[i]); end;
procedure V(a: TA); begin P(a); end;
function F(const x: string): TA; begin Result := [x, x + x]; end;
var a, b: TA; aa: TAA; r: TR; x: string; f5: array[0..2] of TS; sh: TShA; i: Integer;
begin
  x := 'longer than'; a := ['one', x, 'three']; P(a); P(F('abc')); SetLength(aa, 2); aa[0] := [x, 'b']; aa[1] := ['c']; P(aa[0]); P(aa[1]); P2([a, F('zz')]); r.a := [x]; P(r.a);
  a := a + TA(['p', x]); P(a); a := TA(['q']) + a; P(a); Insert([x, 'i'], a, 1); P(a); f5[0] := 'f0'; f5[1] := x; f5[2] := 'f2'; V(['v', x]);
  sh := [x, 's', x + x]; for i := 0 to High(sh) do Write(sh[i], Length(sh[i]), ' '); WriteLn; b := TA.Create(x, 'b'); P(b); for i := 1 to 1000 do a := [x, 'l']; P(a);
end.
