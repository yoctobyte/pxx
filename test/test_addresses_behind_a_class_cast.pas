{ methods, fields and records behind a cast }
{$mode objfpc}{$H+}
type TEv = procedure(x: Integer) of object; TR = record X, Y: Integer; end; TA = class K: Integer; procedure M(x: Integer); virtual; end; TB = class(TA) O: TA; R: TR; E: TEv; procedure M(x: Integer); override; function G: TA; end;
procedure TA.M(x: Integer); begin WriteLn('A', x, K); end;
procedure TB.M(x: Integer); begin WriteLn('B', x, K); end;
function TB.G: TA; begin Result := O; end;
var a: TA; e: TEv; p: PInteger; b: TB; pr: ^TR;
begin a := TB.Create; b := TB(a); b.O := TA.Create; b.O.K := 5; b.K := 6; e := @TB(a).M; e(1); e := @TB(a).O.M; e(2); e := @TB(a).G.M; e(3); p := @TB(a).K; Inc(p^); p := @TB(a).O.K; Inc(p^, 2); p := @TB(a).R.Y; p^ := 9; pr := @TB(a).R; pr^.X := 8; WriteLn(b.K, b.O.K, b.R.X, b.R.Y); p := @TB(Pointer(a)).G.K; p^ := 1; WriteLn(b.O.K); end.
