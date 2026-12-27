{ TNode with TArray<TNode>, generic too }
{$mode delphi}
type
  TRec<T> = record V: T; Next: TArray<TRec<T>>; end;
  TNode = record N: Integer; Kids: TArray<TNode>; end;
  TBox<T> = record Items: TArray<T>; Sub: TArray<TBox<T>>; function Count: Integer; end;
function TBox<T>.Count: Integer;
var b: TBox<T>;
begin Result := Length(Items); for b in Sub do Inc(Result, b.Count); end;
var r: TRec<Integer>; n: TNode; b: TBox<string>;
begin
  SetLength(r.Next, 2); r.V := 1; r.Next[1].V := 5; SetLength(r.Next[1].Next, 1); r.Next[1].Next[0].V := 7;
  writeln(r.V + r.Next[1].V + r.Next[1].Next[0].V);
  SetLength(n.Kids, 3); n.Kids[2].N := 4; writeln(n.Kids[2].N, Length(n.Kids[0].Kids));
  SetLength(b.Items, 2); SetLength(b.Sub, 2); SetLength(b.Sub[1].Items, 3); writeln(b.Count);
end.
