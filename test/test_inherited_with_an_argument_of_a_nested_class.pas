{ Notify(v, a + 1). }
{$mode objfpc}{$H+}
type
generic TL<T> = class procedure Notify(const v: T; a: Integer); virtual; end;
generic TOL<T> = class(specialize TL<T>) procedure Notify(const v: T; a: Integer); override; end;
procedure TL.Notify(const v: T; a: Integer); begin WriteLn('n', a); end;
procedure TOL.Notify(const v: T; a: Integer); begin inherited Notify(v, a + 1); end;
type
TA = class type TNode = class; TNodes = specialize TOL<TNode>; TNode = class V: Integer; Kids: TNodes; end; end;
TB = class type TNode = class; TNodes = specialize TOL<TNode>; TNode = class W, V: Integer; Kids: TNodes; end; end;
begin TA.TNodes.Create.Notify(nil, 1); TB.TNodes.Create.Notify(TB.TNode.Create, 2); end.
