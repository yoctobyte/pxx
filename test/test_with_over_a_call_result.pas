{ with c.M do: one call, a managed record. }
{$mode objfpc}{$H+}
type TR = record A, B: Integer; end; TM = record A, B: Integer; S: string; end; TC = class N: Integer; function R: TR; function M: TM; function O: TC; function Ri(k: Integer): TR; property PR: TR read R; end;
var c: TC; cnt: Integer;
function TC.R: TR; begin Inc(cnt); Result.A := cnt; Result.B := cnt * 10; end; function TC.M: TM; begin Inc(cnt); Result.A := cnt; Result.B := cnt * 10; Result.S := 's'; end; function TC.O: TC; begin Inc(cnt); Result := Self; end; function TC.Ri(k: Integer): TR; begin Inc(cnt); Result.A := k; Result.B := cnt; end;
function G: TR; begin Inc(cnt); Result.A := cnt; Result.B := 5; end; function Gm: TM; begin Inc(cnt); Result.A := cnt; Result.B := 5; Result.S := 'x'; end;
begin c := TC.Create; c.N := 3;
with c.M do WriteLn(A, B, S); WriteLn(cnt); end.
