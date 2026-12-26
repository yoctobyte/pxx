{ TNode<T> with a field TBox<TNode<T>>. }
{$mode objfpc}
type
  generic TBox<U> = class F: array of U; Count: Integer; procedure Add(const X: U); end;
  generic TNode<T> = class Value: T; Kids: specialize TBox<specialize TNode<T>>; end;
  TStrNode = specialize TNode<Integer>;
procedure TBox.Add(const X: U); begin SetLength(F, Count + 1); F[Count] := X; Inc(Count); end;
var R: TStrNode;
begin R := TStrNode.Create; R.Value := 3; R.Kids := specialize TBox<TStrNode>.Create; R.Kids.Add(R); WriteLn(R.Kids.F[0].Value); end.
