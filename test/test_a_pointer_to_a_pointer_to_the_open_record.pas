{ r.m^^.a }
{$mode objfpc}
type PM = ^TR; PPM = ^PM; TR = record pa: Integer; m: ^PM; n: PPM; l: PM; a: array[0..1] of PM; q: array[0..1] of PPM; end;
var r, s: TR; p: PM; pp: PPM; x: ^PM;
function G: PPM; begin G := @p; end;
begin s.pa := 7; p := @s; r.m := @p; r.n := @p; r.l := p; r.a[1] := p; r.q[1] := @p; pp := @p; x := @p;
 WriteLn(r.l^.pa); WriteLn(pp^^.pa); WriteLn(x^^.pa); WriteLn(r.n^^.pa); WriteLn(r.a[1]^.pa); WriteLn(r.q[1]^^.pa); WriteLn(G()^^.pa);
 WriteLn(r.m^^.pa); r.m^^.pa := 9; WriteLn(s.pa); r.m^ := @r; WriteLn(p = @r); with r.m^^ do pa := 3; WriteLn(r.pa); end.
