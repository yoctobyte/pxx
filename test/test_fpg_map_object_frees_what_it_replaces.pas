{ see below }
{ TFPGMapObject frees what an assignment replaces }
program ad3;
{$mode objfpc}{$H+}
uses fgl, Classes;
type TOb = class N: Integer; constructor Create(a: Integer); destructor Destroy; override; end;
  TM = specialize TFPGMapObject<string, TOb>; TL = specialize TFPGObjectList<TOb>; TMI = specialize TFPGMap<Integer, string>;
constructor TOb.Create(a: Integer); begin N := a; end;
destructor TOb.Destroy; begin Write('~', N, ' '); inherited; end;
var m: TM; l: TL; i, k: Integer; mi: TMI;
begin
  m := TM.Create(True); m.Add('a', TOb.Create(1)); m['b'] := TOb.Create(2); m['a'] := TOb.Create(3); WriteLn('|'); m.Data[0] := TOb.Create(4); WriteLn('|'); m.Delete(0); WriteLn('|'); m.Free; WriteLn;
  l := TL.Create; l.Add(TOb.Create(5)); l.Add(TOb.Create(6)); l.Items[0] := TOb.Create(7); WriteLn('|'); l.Extract(l[1]).Free; WriteLn(l.Count); l.Remove(l[0]); l.Free; WriteLn;
  mi := TMI.Create; mi.Sorted := True; mi.Duplicates := dupIgnore; mi.Add(3, 'c'); mi.Add(1, 'a'); mi.AddOrSetData(3, 'z'); for i := 0 to mi.Count - 1 do Write(mi.Keys[i], mi.Data[i]); WriteLn(mi.Find(3, k), k); mi.Free;
end.
