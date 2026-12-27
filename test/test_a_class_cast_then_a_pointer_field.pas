{ TFoo(o).Ptr^.n }
{$mode objfpc}{$H+}
uses Classes;
type PF = ^TF; TF = record idx: Integer; end; TM = class font: PF; name: string; end;
var L: TList; m: TM; a: Integer; r: Integer;
begin L := TList.Create; m := TM.Create; New(m.font); m.font^.idx := 7; L.Add(m); a := 7; r := 0;
 if a <> TM(L[r]).font^.idx then WriteLn('ne') else WriteLn('eq'); while (r >= 0) and ((a = 1) or (a <> TM(L[r]).font^.idx)) do Dec(r); WriteLn(r, TM(L[0]).font^.idx); end.
