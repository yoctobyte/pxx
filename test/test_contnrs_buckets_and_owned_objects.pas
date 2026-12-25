{ The rest of Contnrs. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, Contnrs;
type TD = class N: Integer; constructor Create(a: Integer); destructor Destroy; override; end;
  TIt = class C: Integer; procedure P(Item: Pointer; const Key: string; var Continue: Boolean); procedure S(Item: string; const Key: string; var Continue: Boolean); end;
  TNH = class(TFPHashObject) end;
constructor TD.Create(a: Integer); begin N := a; end; destructor TD.Destroy; begin Write('~', N, ' '); inherited; end;
procedure TIt.P(Item: Pointer; const Key: string; var Continue: Boolean); begin Write(Key, PtrInt(Item), ' '); Inc(C); Continue := C < 4; end;
procedure TIt.S(Item: string; const Key: string; var Continue: Boolean); begin Write(Key, Item, ' '); end;
procedure ObjIt(Item: TObject; const Key: string; var Continue: Boolean); begin Write(Key, TD(Item).N, ' '); end;
procedure HC(d, a: Pointer); begin Write(PtrInt(d), ' '); end;
procedure BP(AInfo, AItem, AData: Pointer; out AContinue: Boolean); begin Inc(PInteger(AInfo)^, PtrInt(AData)); AContinue := True; end;
procedure A; var h: TFPHashList; i: PtrInt; o: TFPHashObjectList; n: TNH;
begin
  h := TFPHashList.Create; for i := 1 to 40 do h.Add('k' + IntToStr(i), Pointer(i)); WriteLn(PtrInt(h.Find('k17')), h.FindIndexOf('k40'), h.Find('zz') = nil, h.Count, h.NameOfIndex(3), h.HashOfIndex(3));
  h.Delete(0); WriteLn(PtrInt(h.Find('k17')), h.FindIndexOf('k17'), h.FindIndexOf('k1')); WriteLn(h.Rename('k17', 'new'), PtrInt(h.Find('new')), h.Find('k17') = nil); h.Add('dup', Pointer(100)); h.Add('dup', Pointer(200)); WriteLn(PtrInt(h.Find('dup')), h.Add('nil', nil), h.FindIndexOf('nil'));
  h.Remove(Pointer(5)); h.Extract(Pointer(6)); h[0] := nil; h.Pack; WriteLn(h.Count); h.Count := 4; h.ForEachCall(@HC, nil); WriteLn; try h.Delete(9); except on E: Exception do WriteLn(E.ClassName, ' ', E.Message); end; h.Free;
  o := TFPHashObjectList.Create; o.Add('a', TD.Create(1)); o.Add('b', TD.Create(2)); o.Add('c', TD.Create(3)); WriteLn(TD(o.Find('b')).N, o.FindIndexOf('c'), o.NameOfIndex(0)); o.Delete(0); WriteLn(o.FindIndexOf('c')); o.Extract(o[0]).Free; o.Clear; WriteLn(o.Count); o.Free;
  o := TFPHashObjectList.Create(True); n := TNH.Create(o, 'first'); TNH.Create(o, 'second'); n.Rename('uno'); WriteLn(o.Find('uno') = n, n.Name, o.Find('first') = nil, TNH(o[1]).Name); o.Free;
end;
procedure B; var d: TFPDataHashTable; s: TFPStringHashTable; o: TFPObjectHashTable; i: PtrInt; it: TIt; b, b2: TBucketList; k: Integer; p: Pointer;
begin
  WriteLn(RSHash('hello', 196613), ' ', RSHash('a longer key with spaces', 53)); it := TIt.Create;
  d := TFPDataHashTable.CreateWith(60, @RSHash); for i := 1 to 90 do d.Add('k' + IntToStr(i), Pointer(i)); WriteLn(d.HashTableSize, ' ', d.Count, ' ', d.VoidSlots, ' ', d.MaxChainLength, ' ', d.Density, ' ', d.NumberOfCollisions, ' ', d.LoadFactor:0:3, d.AVGChainLen:0:3, PtrInt(d['k7']), d['none'] = nil);
  WriteLn(PtrInt(d.Iterate(@it.P))); try d.Add('k3', nil); except on E: EDuplicate do WriteLn(E.Message); end; d['k3'] := Pointer(33); d['q'] := Pointer(5); d.Delete('k1'); d.Delete('nokey'); WriteLn(PtrInt(d['k3']), d.Count); d.HashTableSize := 200; it.C := 0; WriteLn(d.HashTableSize, PtrInt(d['k90']), PtrInt(d.Iterate(@it.P))); try d.HashFunction := @RSHash; except on E: Exception do WriteLn(E.ClassName, E.Message); end; d.Clear; WriteLn(d.Count, d.IsEmpty); d.Free;
  s := TFPStringHashTable.Create; s.Add('x', 'ex'); s['y'] := 'why'; s['x'] := 'eks'; WriteLn(s['x'], s['y'], '[', s['z'], ']', s.Count, THTStringNode(s.Find('y')).Data, s.HashTableSize); s.Iterate(@it.S); WriteLn; s.Free; it.Free;
  o := TFPObjectHashTable.Create; o.Add('p', TD.Create(1)); o.Add('q', TD.Create(2)); o.Delete('p'); o.Iterate(@ObjIt); WriteLn(TD(o['q']).N); o.Free; WriteLn;
  b := TBucketList.Create; for i := 1 to 50 do b.Add(Pointer(i * 16), Pointer(i)); k := 0; b.ForEach(@BP, @k); WriteLn(k, b.Exists(Pointer(32)), b.Find(Pointer(48), p), PtrInt(p), PtrInt(b.Remove(Pointer(48))), b.Exists(Pointer(48)), PtrInt(b[Pointer(64)])); b[Pointer(64)] := nil; b2 := TBucketList.Create(bl2); b2.Assign(b); k := 0; b2.ForEach(@BP, @k); WriteLn(k); try p := b[Pointer(48)]; except on E: Exception do WriteLn(E.ClassName); end; b.Free; b2.Free;
end;
begin A; B; end.
