{ an array of Double for a procedural variable (32-bit targets) }
{$mode objfpc}
type T2 = array of Double;
function M1(const a: array of Double): Double; var x: Double; begin Result := a[0]; for x in a do if x > Result then Result := x; end;
function M2(const a: array of Double): Double; var x: Double; i: Integer; begin Result := a[0]; for i := 0 to High(a) do begin x := a[i]; if x > Result then Result := x; end; end;
function M3(const a: array of Double): Double; var x: Double; begin Result := 0; for x in a do Result := Result + x; end;
function Three(d: Integer): Double; begin if d = 0 then Result := 3 else Result := Three(d - 1); end;
var f: function(const a: array of Double): Double; d: T2; i: Integer;
begin
 SetLength(d, 3); d[0] := 1; d[1] := 4; d[2] := 3;
 WriteLn(M1(d):0:1, M2(d):0:1, M3(d):0:1); f := @M1; WriteLn(f(d):0:1); f := @M2; WriteLn(f(d):0:1); f := @M3; WriteLn(f(d):0:1);
 for i := 0 to 2 do d[i] := Three(i) + i; WriteLn(d[0]:0:1, d[1]:0:1, d[2]:0:1);
end.
