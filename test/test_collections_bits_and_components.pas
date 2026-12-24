{$mode objfpc}{$H+}
{ collections, bits, interface lists, components, the class registry }
uses SysUtils, Classes;
var Dead: Integer;
type
  TIt = class(TCollectionItem) public v: Integer; procedure Assign(s: TPersistent); override; destructor Destroy; override; end;
  TCol = class(TOwnedCollection) procedure Update(Item: TCollectionItem); override; procedure Notify(Item: TCollectionItem; a: TCollectionNotification); override; end;
  TOwn = class(TPersistent) function GetNamePath: string; override; end;
  IFoo = interface ['{11111111-2222-3333-4444-555555555556}'] function Id: Integer; end;
  TFoo = class(TInterfacedObject, IFoo) k: Integer; constructor Create(n: Integer); function Id: Integer; destructor Destroy; override; end;
  TC = class(TComponent) protected procedure Notification(c: TComponent; op: TOperation); override; end;
  TIP = class(TInterfacedPersistent, IFoo) function Id: Integer; destructor Destroy; override; end;
procedure TIt.Assign(s: TPersistent); begin if s is TIt then v := TIt(s).v else inherited; end;
destructor TIt.Destroy; begin Write('-', v, ' '); inherited; end;
procedure TCol.Update(Item: TCollectionItem); begin if Item = nil then Write('U ') else Write('u', Item.Index, ' '); end;
procedure TCol.Notify(Item: TCollectionItem; a: TCollectionNotification); begin Write('n', Ord(a), ' '); inherited; end;
function TOwn.GetNamePath: string; begin Result := 'own'; end;
constructor TFoo.Create(n: Integer); begin k := n; end;
function TFoo.Id: Integer; begin Result := k; end;
destructor TFoo.Destroy; begin Inc(Dead); inherited; end;
procedure TC.Notification(c: TComponent; op: TOperation); begin inherited; Write(Name, ':', c.Name, '/', Ord(op), ' '); end;
function TIP.Id: Integer; begin Result := 77; end;
destructor TIP.Destroy; begin Write('ip '); inherited; end;
function Cmp(a, b: TCollectionItem): Integer; begin Result := TIt(a).v - TIt(b).v; end;
const Map: array[0..1] of TIdentMapEntry = ((Value: 5; Name: 'five'), (Value: 6; Name: 'six'));
var c, d: TCol; o: TOwn; i, n: Integer; it: TCollectionItem; b, b2: TBits; il: TInterfaceList; x: IInterface; p, q, r: TC; s: string; tl: TThreadList; ip: TIP; fo: IFoo; h, h2: array[0..15] of Char; sl: TStringList; e: TNotifyEvent; ss: TShiftState;
procedure Tr(k: Integer); begin try case k of 0: b[100] := b[200]; 1: q.Name := 'p1'; 2: q.Name := '9x'; 3: FindClass('Nope'); 4: il[9]; 5: c.Items[44].Free; 6: o.Assign(p); 7: b.SetIndex(-2); 8: RegisterClassAlias(TIt, 'TOwn') end; WriteLn('fine') except on z: Exception do WriteLn(k, z.ClassName, ' ', z.Message) end; end;
begin
  o := TOwn.Create; c := TCol.Create(o, TIt); for i := 1 to 5 do TIt(c.Add).v := i * 7 mod 5; WriteLn; for it in c do Write(TIt(it).v, it.ID, it.Index, ' '); WriteLn(c.Count, c.GetNamePath, c.Items[1].GetNamePath, c.Items[1].DisplayName, c.Owner = o); c.Sort(@Cmp); WriteLn; for it in c do Write(TIt(it).v, ' '); c.Delete(1); c.Insert(0); WriteLn(c.Items[0].ID, c.FindItemID(3) <> nil, c.FindItemID(33) = nil); d := TCol.Create(nil, TIt); d.Assign(c); WriteLn(d.Count, d.GetNamePath); d.Items[1].Index := 3; d.Items[0].Collection := c; WriteLn(c.Count, d.Count); d.BeginUpdate; d.Clear; d.EndUpdate; WriteLn; d.Free; c.Free; WriteLn;
  b := TBits.Create(10); b2 := TBits.Create; b[3] := True; b[9] := True; b.SetOn(40); WriteLn(b.Size, b[3], b[4], b.OpenBit, ' ', b.FindFirstBit(True), b.FindNextBit, b.FindNextBit, b.FindNextBit, b.FindPrevBit); b2.CopyBits(b); WriteLn(b2.Equals(b), b2.Size); b2.Clear(3); b2.OrBits(b); b2[5] := True; b2.XorBits(b); WriteLn(b2.FindFirstBit(True), b2.FindNextBit); b2.NotBits(b2); WriteLn(b2.FindFirstBit(True)); b.AndBits(b2); WriteLn(b.FindFirstBit(True), b.FindFirstBit(False)); 
  il := TInterfaceList.Create; for i := 1 to 3 do il.Add(TFoo.Create(i)); x := il[1]; WriteLn(il.Count, il.IndexOf(x), (il.First as IFoo).Id, (il.Last as IFoo).Id); il.Exchange(0, 2); il.Delete(0); WriteLn; il.Remove(x); WriteLn(il.Count); for x in il do Write((x as IFoo).Id, ' '); x := nil; il.Clear; WriteLn; 
  p := TC.Create(nil); p.Name := 'p0'; q := TC.Create(p); q.Name := 'q'; r := TC.Create(p); r.Name := 'p1'; WriteLn; WriteLn(q.ComponentIndex, r.ComponentIndex, p.ComponentCount, r.GetNamePath, p.FindComponent('P1') = r, r.HasParent); r.ComponentIndex := 0; WriteLn(q.ComponentIndex); q.FreeNotification(r); q.Free; WriteLn; p.DestroyComponents; WriteLn(p.ComponentCount, csDestroying in p.ComponentState); q := TC.Create(p); q.Name := 'q'; r := TC.Create(p); r.Name := 'p1'; WriteLn;
  RegisterClasses([TIt, TC]); RegisterClass(TOwn); WriteLn(GetClass('tc') = TC, GetClass('zz') = nil, FindClass('TOwn').ClassName); 
  for i := 0 to 8 do if i <> 5 then Tr(i); p.Free; WriteLn;
  tl := TThreadList.Create; tl.Add(o); tl.Add(o); with tl.LockList do try WriteLn(Count) finally tl.UnlockList end; tl.Duplicates := dupAccept; tl.Add(o); WriteLn(tl.LockList.Count); tl.UnlockList; tl.Remove(o); tl.Clear; tl.Free;
  ip := TIP.Create; fo := ip; WriteLn(fo.Id); fo := nil; WriteLn('alive'); ip.Free; WriteLn;
  WriteLn(IdentToInt('SIX', n, Map), n, IntToIdent(5, s, Map), s, IntToIdent(9, s, Map)); BinToHex('aZ~'#1, @h, 4); s := ''; for i := 0 to 7 do s := s + h[i]; WriteLn(s, HexToBin(@h, @h2, 4), h2[0], h2[1]); WriteLn(HexToBin('4142g0', @h2, 3));
  sl := TStringList.Create; WriteLn(ExtractStrings([','], [' '], 'a, b,,"c,d" e, ', sl), sl.CommaText); sl.Clear; WriteLn(ExtractStrings([','], [' '], 'a, b,,''c,d'' e,', sl, True), sl.CommaText); e := nil; ss := [ssShift, ssCtrl]; WriteLn(Assigned(e), ssAlt in ss, Ord(taCenter));
end.
