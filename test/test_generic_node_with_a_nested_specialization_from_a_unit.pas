{ a node type that lists itself, from units }
{$mode objfpc}{$H+}
uses ugenconstsnode;
type TN = specialize TNode<Integer>;
var n: TN;
begin
  n := TN.Create; n.D := 42; n.C.Add(n); WriteLn(n.C.Back.D);
end.
