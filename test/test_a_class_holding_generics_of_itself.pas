{ TList, TDictionary, TArray, TStack of the class itself; interfaces too. }
{$mode delphi}
uses Generics.Collections;
type
  IVisitor = interface ['{11111111-2222-3333-4444-555555555555}'] procedure Go(const l: TList<IVisitor>); end;
  TBase = class Name: string; end;
  TNode = class(TBase) private FKids: TObjectList<TNode>; FBy: TDictionary<string, TNode>; FUp: TList<TNode>; FArr: TArray<TNode>; function GetKid(i: Integer): TNode; public
    constructor Create(const n: string); destructor Destroy; override; function Add(const n: string): TNode; function Find(const n: string): TNode; function Total: Integer; function All: TArray<TNode>; property Kids[i: Integer]: TNode read GetKid; default; property List: TObjectList<TNode> read FKids; end;
  TOther = class Q: TQueue<TNode>; Me: TStack<TOther>; end;
  TV = class(TInterfacedObject, IVisitor) procedure Go(const l: TList<IVisitor>); end;
procedure TV.Go(const l: TList<IVisitor>); begin WriteLn('v', l.Count); end;
constructor TNode.Create(const n: string); begin inherited Create; Name := n; FKids := TObjectList<TNode>.Create(True); FBy := TDictionary<string, TNode>.Create; FUp := TList<TNode>.Create; end;
destructor TNode.Destroy; begin Write('~', Name); FUp.Free; FBy.Free; FKids.Free; inherited; end;
function TNode.Add(const n: string): TNode; begin Result := TNode.Create(n); FKids.Add(Result); FBy.Add(n, Result); Result.FUp.Add(Self); SetLength(FArr, Length(FArr) + 1); FArr[High(FArr)] := Result; end;
function TNode.Find(const n: string): TNode; begin if not FBy.TryGetValue(n, Result) then Result := nil; end;
function TNode.Total: Integer; var k: TNode; begin Result := 1; for k in FKids do Inc(Result, k.Total); end;
function TNode.All: TArray<TNode>; begin Result := FArr; end; function TNode.GetKid(i: Integer): TNode; begin Result := FKids[i]; end;
var r, k: TNode; o: TOther; l: TList<IVisitor>; v: IVisitor;
begin r := TNode.Create('r'); r.Add('a').Add('b'); r.Add('c'); WriteLn(r.Total, r.Find('c').Name, r.Find('x') = nil, r[0][0].Name, r.List.Count, r[1].FUp[0].Name); for k in r.All do Write(k.Name); WriteLn;
  o := TOther.Create; o.Q := TQueue<TNode>.Create; o.Q.Enqueue(r); o.Me := TStack<TOther>.Create; o.Me.Push(o); WriteLn(o.Me.Pop.Q.Dequeue.Name); r.Free; WriteLn; l := TList<IVisitor>.Create; v := TV.Create; l.Add(v); l[0].Go(l); l.Free; end.
