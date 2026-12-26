{ TFPHashList.List }
{$mode objfpc}{$H+}
uses contnrs;
var l: TFPHashList; i: Integer;
begin l := TFPHashList.Create; l.Add('a', Pointer(5)); l.Add('b', Pointer(7)); for i := 0 to l.Count - 1 do WriteLn(PtrUInt(l.List^[i].Data)); l.List^[1].Data := Pointer(9); WriteLn(PtrUInt(l[1]), PtrUInt(l.Find('b'))); l.Free; end.
