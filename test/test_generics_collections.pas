{$mode delphi}
{$H+}
uses SysUtils, Generics.Collections, Generics.Defaults;
type TObj = class N: Integer; constructor Create(a: Integer); destructor Destroy; override; end;
 TPt = record x, y: Integer; end;
constructor TObj.Create(a: Integer); begin N := a; end; destructor TObj.Destroy; begin Write('~', N, ' '); inherited; end;
function Rev(constref a, b: Integer): Integer; begin Result := b - a; end;
var l: TList<Integer>; s: TList<string>; d: TDictionary<string, Integer>; e: TDictionary<Integer, string>; o: TObjectList<TObj>; q: TQueue<string>; k: TStack<Integer>; i, n: Integer; t: string; a: TArray<Integer>; p: TPair<string, Integer>; r: TList<TPt>; pt: TPt; od: TObjectDictionary<Integer, TObj>; ix: SizeInt; h: THashSet<Integer>; sum: Integer;
begin
  l := TList<Integer>.Create; for i := 1 to 10 do l.Add((i * 7) mod 11); for i in l do Write(i, ' '); WriteLn(l.Count);
  l.Sort; for i in l do Write(i, ' '); WriteLn; WriteLn(l.BinarySearch(4, ix), ' ', ix, ' ', l.IndexOf(9), ' ', l.Contains(77), ' ', l.IndexOf(77));
  l.Sort(TComparer<Integer>.Construct(Rev)); for i in l do Write(i, ' '); WriteLn;
  l.Insert(2, 100); l.Delete(0); l.Remove(5); l.Reverse; l.Exchange(0, 1); l.Move(0, 3); for i := 0 to l.Count - 1 do Write(l[i], ' '); WriteLn(l.First, ' ', l.Last);
  l.AddRange([1, 2, 3]); l.InsertRange(1, [8, 9]); l.DeleteRange(3, 4); a := l.ToArray; for i := 0 to High(a) do Write(a[i], ' '); WriteLn(Length(a), ' ', l.LastIndexOf(2));
  try i := l[99]; except on x: Exception do WriteLn(x.ClassName, ': ', x.Message); end;
  l[0] := 42; WriteLn(l[0]); l.Clear; WriteLn(l.Count); l.Free;
  s := TList<string>.Create; s.Add('pear'); s.Add('apple'); s.Add('fig'); s.Sort; for t in s do Write(t, ' '); WriteLn(s.IndexOf('fig'), s.Extract('fig'), s.Count); s.Free;
  d := TDictionary<string, Integer>.Create; d.Add('one', 1); d.Add('two', 2); d.AddOrSetValue('two', 22); d.Add('three', 3); d['three'] := 3;
  WriteLn(d['two'], d.Count, d.ContainsKey('one'), d.ContainsKey('x'), d.ContainsValue(3), d.TryGetValue('three', n), n, d.TryGetValue('no', n));
  try d.Add('one', 5); except on x: Exception do WriteLn(x.ClassName, ': ', x.Message); end; try n := d['nope']; except on x: Exception do WriteLn(x.ClassName, ': ', x.Message); end;
  sum := 0; for p in d do sum := sum + p.Value * Length(p.Key); WriteLn(sum); sum := 0; for t in d.Keys do Inc(sum, Length(t)); for n in d.Values do Inc(sum, n); WriteLn(sum); d.Remove('one'); WriteLn(d.Count, d.Keys.Count, Length(d.ToArray)); d.Free;
  e := TDictionary<Integer, string>.Create; for i := 1 to 1000 do e.Add(i * 3, IntToStr(i)); for i := 1 to 500 do e.Remove(i * 6); WriteLn(e.Count, ' ', e[9], ' ', e.ContainsKey(6), ' ', e.ContainsKey(2997)); e.Clear; WriteLn(e.Count); e.Free;
  o := TObjectList<TObj>.Create; for i := 1 to 4 do o.Add(TObj.Create(i)); o.Delete(1); WriteLn(o.Count, o[1].N); o.Free; WriteLn; o := TObjectList<TObj>.Create(False); o.Add(TObj.Create(9)); o[0].Free; o.Free; WriteLn;
  q := TQueue<string>.Create; q.Enqueue('a'); q.Enqueue('b'); q.Enqueue('c'); WriteLn(q.Dequeue, q.Peek, q.Count); for t in q do Write(t); WriteLn; q.Free;
  k := TStack<Integer>.Create; k.Push(1); k.Push(2); k.Push(3); WriteLn(k.Pop, k.Peek, k.Count); for i in k do Write(i); WriteLn; try k.Clear; k.Pop; except on x: Exception do WriteLn(x.ClassName); end; k.Free;
  r := TList<TPt>.Create; pt.x := 3; pt.y := 4; r.Add(pt); pt.x := 5; r.Add(pt); WriteLn(r[1].x, r[0].x, r.IndexOf(pt)); r.Free;
  od := TObjectDictionary<Integer, TObj>.Create([doOwnsValues]); od.Add(1, TObj.Create(11)); od.Add(2, TObj.Create(12)); od.Remove(1); od.AddOrSetValue(2, TObj.Create(13)); od.Free; WriteLn;
  h := THashSet<Integer>.Create; WriteLn(h.Add(3), h.Add(3), h.Add(4), h.Contains(4), h.Count, h.Remove(3), h.Contains(3)); h.Free;
end.
