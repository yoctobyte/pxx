program test_untyped_fpslist;
{$mode objfpc}{$H+}
uses sysutils, fgl;
type
  TRec = packed record a: Integer; b: Word; end; PRec = ^TRec;
  TCmp = class n: Integer; function ByA(x, y: Pointer): Integer; end;
  TCnt = class(TFPSList) protected procedure Deref(Item: Pointer); override; procedure CopyItem(Src, Dest: Pointer); override; end;
  TIL = specialize TFPGList<Integer>;
function TCmp.ByA(x, y: Pointer): Integer; begin Inc(n); Result := PRec(x)^.a - PRec(y)^.a; end;
procedure TCnt.Deref(Item: Pointer); begin write('-', PRec(Item)^.a, ' '); inherited Deref(Item); end;
procedure TCnt.CopyItem(Src, Dest: Pointer); begin write('+', PRec(Src)^.a, ' '); inherited CopyItem(Src, Dest); end;
var l, m: TFPSList; r, x: TRec; i: Integer; c: TCmp; k: TCnt; g: TIL; q: Pointer;
procedure Show(z: TFPSList); var i: Integer; begin write(z.Count, '/', z.Capacity, ':'); for i := 0 to z.Count - 1 do write(' ', PRec(z[i])^.a, ',', PRec(z.Items[i])^.b); writeln; end;
begin
  l := TFPSList.Create(SizeOf(TRec)); writeln(l.ItemSize, l.First = nil, l.Last = nil, l.List = nil, l.ItemIsManaged);
  for i := 1 to 9 do begin r.a := i * 7 mod 10; r.b := i; write(l.Add(@r), ' '); end; Show(l);
  r.a := 99; r.b := 1; l.Insert(3, @r); l.Insert(0, @r); x.a := 5; x.b := 5; PRec(l.Insert(l.Count))^ := x; Show(l); writeln(l.IndexOf(@r), ' ', l.IndexOf(@x), ' ', l.Remove(@r)); x.b := 77; writeln(l.IndexOf(@x), l.Remove(@x)); Show(l);
  c := TCmp.Create; l.Sort(@c.ByA); for i := 0 to l.Count - 1 do write(PRec(l[i])^.a, ' '); writeln; l.Exchange(0, 1); l.Move(0, 4); l.Delete(2); l.First := @x; l.Last := @r; l[1] := @r; Show(l); writeln(PRec(l.First)^.b, PRec(l.Last)^.a, PRec(l.List)^.a);
  r.a := 99; r.b := 1; l.Extract(@r, @x); writeln(x.a, ' ', x.b); r.a := 1234; l.Extract(@r, @x); writeln(x.a, ' ', x.b); m := TFPSList.Create(SizeOf(TRec)); m.Assign(l); m.AddList(l); Show(m); m.DeleteRange(1, 5); Show(m); m.Count := 2; m.Count := 4; Show(m); m.Pack; Show(m); m.Clear; Show(m);
  try l.Items[50]; except on e: EListError do writeln(e.Message); end; try l.Insert(-1, @r); except on e: EListError do writeln(e.Message); end;
  k := TCnt.Create(SizeOf(TRec)); for i := 1 to 4 do begin r.a := i; k.Add(@r); end; k.Insert(1, @r); k[0] := @r; k.Delete(2); k.Extract(@r, @x); writeln('|'); k.Free; writeln('|');
  m.Free; m := TFPSList.Create; writeln(m.ItemSize = SizeOf(Pointer)); q := c; m.Add(@q); writeln(TObject(PPointer(m[0])^) = c); m.Free; l.Free; c.Free;
  g := TIL.Create; for i := 5 downto 1 do g.Add(i); g.Insert(0, 9); writeln(g.IndexOf(3), g.First, g.Last, g.Remove(4), g.Count, TFPSList(g).Count, PInteger(TFPSList(g)[0])^); g.Free;
end.
