{$mode delphi}
uses Generics.Collections;
var l: TList<Integer>; d: TDictionary<Integer, string>; o: TObjectList<TObject>; h: THashSet<string>; i: Integer; s: TStack<Integer>;
begin
  l := TList<Integer>.Create; l.AddRange([3, 1, 2]); l.Sort; for i in l do Write(i); WriteLn;
  d := TDictionary<Integer, string>.Create; d.Add(5, 'five'); WriteLn(d[5], d.ContainsValue('five'));
  o := TObjectList<TObject>.Create; o.Add(TObject.Create); o.Free; h := THashSet<string>.Create; h.Add('a'); h.Add('a'); WriteLn(h.Count);
  s := TStack<Integer>.Create; s.Push(1); s.Push(2); WriteLn(s.Pop, s.Count);
end.
