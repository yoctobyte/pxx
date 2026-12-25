{ The same on record methods, and a static method called bare by another. }
{$mode objfpc}{$modeswitch advancedrecords}
type TA = array of Integer; TC = class N: Integer; function Me: TC; end;
 TR = record x: Integer; r: record q: Integer; end; s: array[0..1] of Integer; class function Mk(a: Integer): TR; static; class function Z: TR; static; function Up: TR; class function C: TC; static; class function A: TA; static; class function P: PInteger; static; class function S0: string; static; class procedure Go(n: Integer); static; end; PR = ^TR;
function TC.Me: TC; begin Result := Self; end;
class function TR.Mk(a: Integer): TR; begin Result.x := a; Result.r.q := a * 2; Result.s[1] := 70 + a; end; class function TR.Z: TR; begin Result := Mk(3); end; function TR.Up: TR; begin Result := Self; Inc(Result.x); end;
class function TR.C: TC; begin Result := TC.Create; Result.N := 11; end; class function TR.A: TA; begin SetLength(Result, 2); Result[1] := 21; end; var g: Integer = 31; class function TR.P: PInteger; begin Result := @g; end; class function TR.S0: string; begin Result := 'abc'; end; class procedure TR.Go(n: Integer); begin if n > 0 then begin Write(n); Go(n - 1); end else WriteLn; end;
var i: Integer; v: TR;
begin i := TR.Mk(5).x; WriteLn(i, TR.Mk(6).x, TR.Z.x, TR.Z.r.q, TR.Mk(1).s[1]); WriteLn(TR.Z.Up.x, TR.Mk(1).Up.Up.x); if TR.Z.x = 3 then WriteLn('ok'); WriteLn(TR.C.N, TR.C.Me.N, TR.A[1], TR.P^, TR.S0[2]); v := TR.Mk(9).Up; WriteLn(v.x); TR.Go(3); TR.C.Me.Free; TR.P^ := 5; WriteLn(g, Length(TR.S0), Length(TR.A)); end.
