{ p^.pa[k](3) }
{$mode objfpc}{$H+}
type TM = function(c: Integer): Boolean; PM = ^TR; TR = record pa: array[0..9] of TM; pc: TM; m: ^PM; end; int = Integer;
function F(c: Integer): Boolean; begin Result := c > 2; end;
var r: TR; p: PM; k: Integer;
begin p := @r; r.pa[3] := @F; r.pc := @F; k := 5; p := @r; r.m := @p; if not p^.pa[k - int(2)](3) then WriteLn('no'); if p^.pa[k - 2](1) then WriteLn('bad') else WriteLn('ok');
 if not r.pa[k - int(2)](1) then WriteLn('n2'); end.
