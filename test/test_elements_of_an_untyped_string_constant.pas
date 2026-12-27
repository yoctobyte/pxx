{ also Length of a WideChar, SimpleRoundTo with its default }
{$mode objfpc}
uses Math;
const M = 'abc';
var i: Integer; p: PChar; w: WideChar; d: Double;
begin
  WriteLn(Byte(M[0]), Ord(M[0]), M[1]); i := 2; p := @M[i]; WriteLn(M[i], p); p := @M[3]; WriteLn(p);
  w := 'q'; WriteLn(Length(w)); d := 2.347; WriteLn(SimpleRoundTo(d):0:3);
end.
