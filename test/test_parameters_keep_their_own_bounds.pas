{ R+: Integer parameters of a function with a subrange result }
{$mode objfpc}{$H+}{$R+}
uses SysUtils;
type TS = 1..10; TC = class function M(x: Integer; s: TS; y: Integer): TS; class function K(y: Integer): TS; static; end;
procedure Ck(p: TProcedure); begin end;
function A(x: Integer; s: TS; y: Integer): TS;
  procedure N(z: Integer); begin y := z * 100; s := z mod 10 + 1; end;
begin x := x * 50; y := y * 70; Write(x, ' ', y, ' '); N(x div 50); Write(y, ' ', s, ' '); Result := s; end;
function TC.M(x: Integer; s: TS; y: Integer): TS; begin x := x * 50; y := y + 500; Write(x, ' ', y, ' '); s := x div 20; Result := s; end;
class function TC.K(y: Integer): TS; begin y := y * 20; Write(y, ' '); Exit(y); end;
function O(var v: TS; const c: Integer; out w: Integer): TS; begin w := c * 40; v := c; Exit(v); end;
function AR(a: array of TS; n: Integer): TS; begin n := n * 100; a[0] := n div 100; Write(n, ' '); Result := a[0]; end;
var i, w: Integer; c: TC; v: TS;
begin c := TC.Create;
  for i := 9 to 11 do begin
    try WriteLn(A(i, 1, i)); except on e: Exception do WriteLn(e.ClassName); end;
    try WriteLn(c.M(i, 1, i)); except on e: Exception do WriteLn(e.ClassName); end;
    try WriteLn(TC.K(i div 9)); except on e: Exception do WriteLn(e.ClassName); end;
    try Write(O(v, i, w)); WriteLn(' ', w); except on e: Exception do WriteLn(e.ClassName); end;
    try WriteLn(AR([1, 2], i)); except on e: Exception do WriteLn(e.ClassName); end;
  end; c.Free;
end.
