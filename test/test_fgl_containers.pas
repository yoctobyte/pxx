{ The fgl unit: lists, maps, object and interface owners, errors. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, fgl;
type TO1 = class N: Integer; constructor Create(a: Integer); destructor Destroy; override; end;
 TI1 = interface function V: Integer; end; TIm = class(TInterfacedObject, TI1) F: Integer; constructor Create(a: Integer); function V: Integer; destructor Destroy; override; end;
 TR = record a, b: Integer; end;
 TSL = specialize TFPGList<string>; TOL = specialize TFPGObjectList<TO1>; TIL = specialize TFPGInterfacedObjectList<TI1>; TMS = specialize TFPGMap<string, string>; TMI = specialize TFPGMap<Integer, string>; TMO = specialize TFPGMapObject<string, TO1>; TMF = specialize TFPGMapInterfacedObjectData<Integer, TI1>; TMR = specialize TFPGMap<Integer, TR>;
 TMyL = class(TSL) procedure Dump; end;
constructor TO1.Create(a: Integer); begin N := a; end; destructor TO1.Destroy; begin Write('~', N, ' '); inherited; end;
constructor TIm.Create(a: Integer); begin F := a; end; function TIm.V: Integer; begin Result := F; end; destructor TIm.Destroy; begin if F < 40 then Write('i', F, ' '); inherited; end;
procedure TMyL.Dump; var s: string; begin for s in Self do Write(s, ' '); WriteLn(Count); end;
function CS(const a, b: string): Integer; begin Result := CompareStr(a, b); end; function CO(const a, b: TO1): Integer; begin Result := b.N - a.N; end; function CR(const a, b: Integer): Integer; begin Result := b - a; end;
var l, l2: TMyL; o: TOL; i, k: Integer; il: TIL; ms: TMS; mi: TMI; mo: TMO; mf: TMF; mr: TMR; s: string; r: TR; x: TO1; t: TI1;
procedure Er(n: Integer); begin try case n of 0: l[99]; 1: l.Delete(-1); 2: l.Insert(50, 'x'); 3: ms['nope']; 4: ms.InsertKey(0, 'z'); 5: mi.Find(1, k); 6: ms.Keys[0] := 'x'; 7: l.Exchange(0, 77); 8: l.Capacity := 1; 9: mi.Data[9] := 'q'; end; WriteLn(n, ' ok'); except on E: Exception do WriteLn(n, ' ', E.ClassName, ' ', Copy(E.Message, 1, 16)); end; end;
procedure Ints;
begin
 il := TIL.Create; il.Add(TIm.Create(1)); il.Add(TIm.Create(2)); t := il[1]; il.Insert(0, TIm.Create(3)); WriteLn(il.IndexOf(t), il[0].V); il.Delete(1); il.Clear; WriteLn('cl'); t := nil; il.Free;
end;
procedure Maps;
begin
 mf := TMF.Create; mf[4] := TIm.Create(44); WriteLn(mf[4].V); mf.Free;
end;
begin
 l := TMyL.Create; for i := 1 to 12 do l.Add(IntToStr(i * 7 mod 13)); l.Dump; l.Sort(@CS); l.Dump; l.Move(0, 3); l.Exchange(1, 2); l.DeleteRange(4, 5); l.Insert(1, 'new'); l.Dump; WriteLn(l.IndexOf('new'), l.Remove('new'), l.Remove('zz'), l.First, l.Last); l.First := 'F'; l.Last := 'L'; l[2] := 'two'; l.Dump; l2 := TMyL.Create; l2.Assign(l); l2.AddList(l); l2.Dump; l2.Count := 3; l2.Dump; l2.Count := 5; l2.Dump; l2.Pack; l2.Dump; WriteLn(l.Extract('two'), '|', l.Extract('none'), '|', l.List^[0]); l.Add(l[0]); l.Dump;
 o := TOL.Create; for i := 1 to 6 do o.Add(TO1.Create(i)); o.Sort(@CO); for x in o do Write(x.N); WriteLn; o.Delete(0); o[1] := TO1.Create(9); x := o.Extract(o[2]); WriteLn(x.N, o.Count); x.Free; o.DeleteRange(0, 1); o.Insert(0, TO1.Create(8)); WriteLn; o.Free; WriteLn; o := TOL.Create(False); o.Add(TO1.Create(1)); x := o[0]; o.Free; x.Free; WriteLn;
 Ints; WriteLn;
 ms := TMS.Create; ms['b'] := 'B'; ms['a'] := 'A'; ms.Add('c', 'C'); ms.Add('a', 'dup'); for i := 0 to ms.Count - 1 do Write(ms.Keys[i], ms.Data[i], ' '); WriteLn(ms.IndexOf('c'), ms.IndexOf('q'), ms.IndexOfData('C')); ms.Sorted := True; for i := 0 to ms.Count - 1 do Write(ms.Keys[i]); WriteLn; WriteLn(ms.Add('b', 'B2'), ms['b'], ms.Count); ms.Duplicates := dupAccept; ms.Add('b', 'B3'); WriteLn(ms.Count, ms.Find('b', k), k, ms.Find('bb', k), k); ms.Remove('b'); WriteLn(ms.Count, ms.TryGetData('c', s), s, ms.TryGetData('x', s), Length(s)); ms.AddOrSetData('c', 'CC'); WriteLn(ms['c']); ms.Duplicates := dupError; try ms.Add('c'); except on E: Exception do WriteLn(E.ClassName, E.Message); end;
 mi := TMI.Create; mi.OnKeyCompare := @CR; for i := 1 to 5 do mi[i * 3 mod 7] := IntToStr(i); mi.Sorted := True; for i := 0 to mi.Count - 1 do Write(mi.Keys[i], '=', mi.Data[i], ' '); WriteLn; mi.Sorted := False; mi.InsertKeyData(1, 77, 's'); WriteLn(mi.Keys[1], mi.Data[1], mi.IndexOf(77));
 for i := 0 to 9 do Er(i);
 mo := TMO.Create(True); mo.Add('x', TO1.Create(5)); mo.Add('y', TO1.Create(6)); mo.Remove('x'); WriteLn(mo['y'].N); mo.Free; WriteLn; Maps; WriteLn; mr := TMR.Create; r.a := 1; r.b := 2; mr[5] := r; WriteLn(mr[5].b, mr.IndexOfData(r)); mr.Free; ms.Free; mi.Free; l.Free; l2.Free;
end.
