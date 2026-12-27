{ the call was dropped }
{$mode objfpc}{$H+}
type PR = ^TR; TM = function(c: PR): Boolean; TR = record n: Integer; pa: array[0..9] of TM; pc: TM; end; PPR = ^TR;
function F(c: PR): Boolean; begin Result := c^.n > 2; end;
var r: TR; q: Pointer;
procedure X(c: PR); var b: Boolean; begin b := PPR(q)^.pc(c); WriteLn(b); b := PPR(q)^.pa[3](c); WriteLn(b); end;
begin r.n := 4; q := @r; r.pa[3] := @F; r.pc := @F; X(@r); end.
