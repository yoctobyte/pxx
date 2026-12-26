{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults;
type
  TPerson = class Name: string; Age: Integer; constructor Create(const n: string; a: Integer); end;
  TPersonCmp = class(TInterfacedObject, IComparer<TPerson>) function Compare(constref L, R: TPerson): Integer; end;
  TKey = record A, B: Integer; class operator Equal(const x, y: TKey): Boolean; class operator Implicit(const s: string): TKey; end;
  TCache<K, V> = class private FD: TDictionary<K, V>; FOrder: TQueue<K>; FMax: Integer; public type TLoader = function(const key: K): V; private FLoad: TLoader; public Misses: Integer; constructor Create(max: Integer; l: TLoader); destructor Destroy; override; function Get(const key: K): V; property Items[const key: K]: V read Get; default; end;
constructor TPerson.Create(const n: string; a: Integer); begin Name := n; Age := a; end;
function TPersonCmp.Compare(constref L, R: TPerson): Integer; begin Result := L.Age - R.Age; if Result = 0 then Result := CompareStr(L.Name, R.Name); end;
class operator TKey.Equal(const x, y: TKey): Boolean; begin Result := (x.A = y.A) and (x.B = y.B); end;
class operator TKey.Implicit(const s: string): TKey; begin Result.A := Length(s); Result.B := Ord(s[1]); end;
constructor TCache<K, V>.Create(max: Integer; l: TLoader); begin FMax := max; FLoad := l; FD := TDictionary<K, V>.Create; FOrder := TQueue<K>.Create; end;
destructor TCache<K, V>.Destroy; begin FOrder.Free; FD.Free; inherited; end;
function TCache<K, V>.Get(const key: K): V; begin if FD.TryGetValue(key, Result) then Exit; Inc(Misses); Result := FLoad(key); if FOrder.Count = FMax then FD.Remove(FOrder.Dequeue); FD.Add(key, Result); FOrder.Enqueue(key); end;
function LoadLen(const s: string): Integer; begin Result := Length(s) * 10; end;
function LoadSq(const i: Integer): string; begin Result := IntToStr(i * i); end;
var l: TObjectList<TPerson>; p: TPerson; c: TCache<string, Integer>; c2: TCache<Integer, string>; k: TKey; d: TObjectDictionary<string, TPerson>; pr: TPair<string, TPerson>; s: string; i: Integer; st: TStack<Integer>; a: TArray<Integer>;
begin
  l := TObjectList<TPerson>.Create(TPersonCmp.Create, True); l.Add(TPerson.Create('zed', 30)); l.Add(TPerson.Create('amy', 30)); l.Add(TPerson.Create('bob', 9)); l.Sort; for p in l do Write(p.Name, p.Age, ' '); p := l.Extract(l[0]); WriteLn(l.Count, p.Name); p.Free; l.Free;
  c := TCache<string, Integer>.Create(2, LoadLen); i := c['a'] + c['bb'] + c['a'] + c['ccc'] + c['a']; WriteLn(i, ' ', c.Misses); c.Free; c2 := TCache<Integer, string>.Create(5, LoadSq); WriteLn(c2[4] + c2[5] + c2[4], c2.Misses); c2.Free;
  k := 'hey'; WriteLn(k.A, k.B, k = 'hxx', k = 'hx');
  d := TObjectDictionary<string, TPerson>.Create([doOwnsValues]); d.Add('x', TPerson.Create('xx', 1)); d.AddOrSetValue('x', TPerson.Create('yy', 2)); for pr in d do WriteLn(pr.Key, pr.Value.Name); if d.ContainsKey('x') and not d.TryGetValue('q', p) then WriteLn(d.Count, p = nil); for s in d.Keys do WriteLn(s); d.Free;
  st := TStack<Integer>.Create; for i := 1 to 4 do st.Push(i * i); WriteLn(st.Pop, st.Peek, st.Count); a := st.ToArray; WriteLn(Length(a), a[0], a[High(a)]); st.Free;
end.
