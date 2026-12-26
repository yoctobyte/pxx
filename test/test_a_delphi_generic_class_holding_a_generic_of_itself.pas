{ ...in mode delphi. }
{$mode delphi}
uses Classes;
type TBox<U> = class F: array of U; Count: Integer; procedure Add(const X: U); end;
  TNode<T> = class Value: T; Kids: TBox<TNode<T>>; end;
  TStrNode = TNode<string>;
procedure TBox<U>.Add(const X: U); begin Inc(Count); end;
var R: TStrNode;
begin R := TStrNode.Create; R.Kids := TBox<TStrNode>.Create; R.Kids.Add(TStrNode.Create); WriteLn(R.Kids.Count); R.Kids.Free; R.Free; end.
