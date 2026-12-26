{ PN = ^TNode after a forward. }
{$mode objfpc}{$H+}
type
TA = class type TNode = class; PN = ^TNode; TNode = class V: Integer; Next: TNode; end; procedure Go(n: TNode); end;
TB = class type TNode = class; PN = ^TNode; TNode = class W, V: Integer; Next: TNode; end; procedure Go(n: TNode); end;
procedure TA.Go(n: TNode); var p: PN; begin p := @n; p^.V := 5; n.Next := n; WriteLn(n.Next.V, ' ', n.InstanceSize); end;
procedure TB.Go(n: TNode); var p: PN; begin p := @n; p^.V := 6; p^.W := 7; n.Next := n; WriteLn(n.Next.V, ' ', n.InstanceSize); end;
begin TA.Create.Go(TA.TNode.Create); TB.Create.Go(TB.TNode.Create); end.
