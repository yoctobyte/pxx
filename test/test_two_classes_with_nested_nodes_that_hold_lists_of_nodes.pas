{ TNode of TA and of TB, owned lists. }
{$mode objfpc}{$H+}
uses Generics.Collections;
type
TA = class type TNode = class; TNodes = specialize TObjectList<TNode>; TNode = class V: Integer; Kids: TNodes; end; var R: TNode; procedure Go; end;
TB = class type TNode = class; TNodes = specialize TObjectList<TNode>; TNode = class W, V: Integer; Kids: TNodes; end; var R: TNode; procedure Go; end;
procedure TA.Go; begin R := TNode.Create; R.Kids := TNodes.Create(True); R.Kids.Add(TNode.Create); R.Kids[0].V := 5; WriteLn(R.Kids.Count, R.Kids[0].V); R.Kids.Free; end;
procedure TB.Go; begin R := TNode.Create; R.Kids := TNodes.Create(True); R.Kids.Add(TNode.Create); R.Kids[0].V := 5; WriteLn(R.Kids.Count, R.Kids[0].V); R.Kids.Free; end;
begin TA.Create.Go; TB.Create.Go; end.
