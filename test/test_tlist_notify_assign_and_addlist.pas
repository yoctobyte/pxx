{ TList: Notify, Assign with an operator, AddList, Expand. }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
type TL = class(TList) protected procedure Notify(p: Pointer; a: TListNotification); override; end;
procedure TL.Notify(p: Pointer; a: TListNotification); begin Write(Ord(a), ':', PtrInt(p), ' '); end;
procedure CB(d, a: Pointer); begin Write(PtrInt(d), ' '); end;
function Mk(const a: array of PtrInt): TList; var i: Integer; begin Result := TList.Create; for i := 0 to High(a) do Result.Add(Pointer(a[i])); end;
procedure Show(l: TList); var i: Integer; begin for i := 0 to l.Count - 1 do Write(PtrInt(l[i]), ' '); WriteLn; end;
procedure Ops; var a, b, c: TList; op: TListAssignOp; begin
  for op := Low(op) to High(op) do begin a := Mk([1, 2, 3, 4]); b := Mk([3, 4, 5]); c := Mk([9, 1, 3]); c.Assign(a, op); Write(Ord(op), ': '); Show(c); c.Assign(a, op, b); Write('   '); Show(c); a.Free; b.Free; c.Free; end; end;
var l: TL; f, g: TFPList;
begin
  l := TL.Create; l.Add(Pointer(1)); l.Add(nil); l.Add(Pointer(2)); l.Insert(0, Pointer(3)); l.Insert(0, nil); l[1] := Pointer(4); l[0] := nil; l[0] := Pointer(8); l[0] := nil; l.Delete(0); l.Extract(Pointer(4)); l.Remove(Pointer(2)); l.Add(Pointer(6)); l.Add(Pointer(7)); l.Pack; l.Exchange(0, 1); l.Count := 5; l.Count := 2; WriteLn; l.Clear; WriteLn('cleared'); l.Add(Pointer(1)); l.Add(Pointer(2)); l.Free; WriteLn('freed');
  f := TFPList.Create; f.Add(Pointer(1)); f.Add(nil); f.Add(Pointer(2)); f.ForEachCall(@CB, nil); g := TFPList.Create; g.Add(Pointer(5)); g.AddList(f); g.Expand; WriteLn(g.Count, g.Capacity >= 4); g.Assign(f); WriteLn(g.Count); f.Free; g.Free; Ops;
end.
