{$mode objfpc}{$H+}
type IQ = interface function A(constref g: TGuid; out O): Integer; function B(constref g: TGuid): Integer; function D(out O): Integer; end;
  C = class(TInterfacedObject, IQ) function A(constref g: TGuid; out O): Integer; function B(constref g: TGuid): Integer; function D(out O): Integer; end;
function C.A(constref g: TGuid; out O): Integer; begin Result := 1; end;
function C.B(constref g: TGuid): Integer; begin Result := 2; end;
function C.D(out O): Integer; begin Result := 3; end;
var q: IQ; g: TGuid; k: Integer; u: IUnknown;
begin
  q := C.Create;
  WriteLn(q.B(g));
  WriteLn(q.D(k));
  WriteLn(q.A(g, k));
  u := q;
  WriteLn(u.QueryInterface(g, k));
end.
