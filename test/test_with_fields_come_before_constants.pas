{ the fields of a with operand named as constants }
{$mode objfpc}{$H+}
const A = 5; B = 6; C = 'k';
type TR = record a: Integer; b: array[0..1] of Integer; c: string; end; TQ = class a, b: Integer; function c: string; end;
function TQ.c: string; begin Result := 'qc'; end;
var r: TR; q: TQ;
procedure P(x: TR; o: TQ); const a = 9; begin with x do WriteLn(a, b[1], c); with o do WriteLn(a, b, c); end;
begin r.a := 1; r.b[0] := 2; r.b[1] := 3; r.c := 's'; q := TQ.Create; q.a := 7; q.b := 8;
with r do begin WriteLn(a, c); WriteLn(b[0]); a := a + 1; b[1] := b[0] + a; end; with q do WriteLn(a + b, c); with q, r do WriteLn(a, b[1]); P(r, q); WriteLn(A, B, C); end.
