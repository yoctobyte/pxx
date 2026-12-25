{ with r do WriteLn(Date). }
{$mode objfpc}
uses SysUtils;
type R = record Date: TDateTime; Time, K: Integer; end; TC = class Now: Integer; function Beep: Integer; end;
function TC.Beep: Integer; begin Result := 5; end;
var x: R; c: TC; y: Integer;
begin x.Date := 2; x.Time := 3; c := TC.Create; c.Now := 7; with x do begin WriteLn(Date:0:1, Time); y := Time + 1; end; with c do WriteLn(Now, Beep, y); with c do Inc(Now); with x, c do begin K := Now; end; WriteLn(x.K, c.Now); end.
