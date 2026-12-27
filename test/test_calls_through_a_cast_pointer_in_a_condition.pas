{ PR(p)^.pa[i](c) }
{$mode objfpc}{$H+}
type PR = ^TR; TM = function(c: PR): Boolean; TR = record pa: array[0..9] of TM; n: Integer; mk: Pointer; end; PPR = ^TR; int = Integer;
function F(c: PR): Boolean; begin Result := c^.n > 2; end;
var r: TR; p: PR; k: Integer;
procedure X(c: PR);
begin  if not PPR(c^.mk)^.pa[c^.n - int(1)](c) then WriteLn('no') else WriteLn('yes'); case c^.n of 4: if not PPR(c^.mk)^.
    pa[c^.n - int(1)](c) then begin WriteLn('no'); end; end; if not PPR(c^.mk)^.pa[3](c) then WriteLn('q'); if PPR(c^.mk)^.pa[3](c) then WriteLn('w'); end;
begin p := @r; r.n := 4; r.mk := p; r.pa[3] := @F; X(p); end.
