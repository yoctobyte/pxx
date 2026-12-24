{$mode objfpc}{$H+}{$interfaces corba}
type IShape = interface ['{11111111-2222-3333-4444-555555555555}'] function Area: LongInt; function Name: string; end;
TSh = class(TInterfacedObject, IShape) function Area: LongInt; virtual; abstract; function Name: string; virtual; end; TSq = class(TSh) function Area: LongInt; override; function Name: string; override; end;
function TSh.Name: string; begin Result := 'sh'; end; function TSq.Area: LongInt; begin Result := 9; end; function TSq.Name: string; begin Result := 'sq/' + inherited Name; end;
var sh: array of TSh; x: TSh; y: TSq; is1: IShape;
begin SetLength(sh, 2); y := TSq.Create; x := y; sh[0] := x; is1 := sh[0]; WriteLn(is1.Area, is1.Name); end.
