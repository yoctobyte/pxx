{ Methods of the lifted class. }
{$mode delphi}
uses Generics.Collections;
type TL<K> = class
  type TNode = class Key: K; Next: TNode; end;
  private M: TDictionary<K, TNode>; F: TNode; public procedure Go; end;
procedure TL<K>.Go; begin F := TNode.Create; F.Next := F; WriteLn(F.Next = F); end;
var c: TL<string>; begin c := TL<string>.Create; c.Go; end.
