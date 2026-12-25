{ Lists of records, a dictionary of lists, owned values, sorting. }
{$mode delphi}
uses SysUtils, Generics.Collections, Generics.Defaults;
type
  TPerson = record Name: string; Age: Integer; class function New(const n: string; a: Integer): TPerson; static; class operator Equal(const a, b: TPerson): Boolean; end;
  TByAge = class(TInterfacedObject, IComparer<TPerson>) function Compare(constref a, b: TPerson): Integer; end;
  TNode<T> = class Value: T; Next: TNode<T>; constructor Create(const v: T; n: TNode<T>); end;
  TStackOf<T> = class private FHead: TNode<T>; FCount: Integer; public procedure Push(const v: T); function Pop: T; function TryPop(out v: T): Boolean; property Count: Integer read FCount; destructor Destroy; override; end;
class function TPerson.New(const n: string; a: Integer): TPerson; begin Result.Name := n; Result.Age := a; end;
class operator TPerson.Equal(const a, b: TPerson): Boolean; begin Result := (a.Name = b.Name) and (a.Age = b.Age); end;
function TByAge.Compare(constref a, b: TPerson): Integer; begin Result := a.Age - b.Age; end;
constructor TNode<T>.Create(const v: T; n: TNode<T>); begin Value := v; Next := n; end;
procedure TStackOf<T>.Push(const v: T); begin FHead := TNode<T>.Create(v, FHead); Inc(FCount); end;
function TStackOf<T>.Pop: T; begin if not TryPop(Result) then raise Exception.Create('empty'); end;
function TStackOf<T>.TryPop(out v: T): Boolean; var n: TNode<T>; begin Result := FHead <> nil; if not Result then Exit; n := FHead; v := n.Value; FHead := n.Next; n.Free; Dec(FCount); end;
destructor TStackOf<T>.Destroy; var v: T; begin while TryPop(v) do; inherited; end;
var l: TList<TPerson>; p: TPerson; d: TDictionary<string, TList<Integer>>; od: TObjectDictionary<string, TObject>; k: string; pr: TPair<string, TList<Integer>>; s: TStackOf<string>; a: TArray<Integer>; i: Integer; si: SizeInt; q: TQueue<Integer>; keys: TArray<string>;
begin
  l := TList<TPerson>.Create(TByAge.Create); l.Add(TPerson.New('bob', 40)); l.Add(TPerson.New('al', 20)); l.Add(TPerson.New('cy', 30)); l.Sort; for p in l do Write(p.Name, p.Age, ' '); WriteLn(l.First.Name, l.Last.Name, p = TPerson.New('bob', 40)); l.Free;
  d := TDictionary<string, TList<Integer>>.Create; for k in TArray<string>.Create('x', 'y', 'x') do begin if not d.ContainsKey(k) then d.Add(k, TList<Integer>.Create); d[k].Add(Length(k) + d.Count); end;
  keys := d.Keys.ToArray; TArrayHelper<string>.Sort(keys); for k in keys do Write(k, d[k].Count, ' '); for pr in d do pr.Value.Free; WriteLn(d.Count); d.Free;
  od := TObjectDictionary<string, TObject>.Create([doOwnsValues]); od.AddOrSetValue('a', TObject.Create); od.AddOrSetValue('a', TObject.Create); WriteLn(od.Count); od.Free;
  s := TStackOf<string>.Create; s.Push('a'); s.Push('b'); WriteLn(s.Pop, s.Count); try s.Pop; s.Pop; except on e: Exception do WriteLn(e.Message); end; s.Push('leak?'); s.Free;
  a := TArray<Integer>.Create(5, 3, 9, 1); TArrayHelper<Integer>.Sort(a); for i in a do Write(i, ' '); if TArrayHelper<Integer>.BinarySearch(a, 5, si) then WriteLn(si);
  q := TQueue<Integer>.Create; q.Enqueue(1); q.Enqueue(2); WriteLn(q.Dequeue, q.Peek, q.Count); q.Free;
end.
