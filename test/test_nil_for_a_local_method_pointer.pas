{ locals and records of a routine }
{$mode objfpc}{$H+}
type TF = function(x: Integer): Integer of object; TR = record A: TF; N: Integer; end;
procedure P; var v: TF = nil; r: TR = (A: nil; N: 4); begin WriteLn(Assigned(v), Assigned(r.A), r.N); end;
procedure Q; var a: array[0..50] of Int64; i: Integer; begin for i := 0 to 50 do a[i] := -1; if a[3] = 0 then WriteLn; end;
begin Q; P; end.
