{ Supports, GetInterface and QueryInterface store a counted reference: the
  variable is released at the end of its scope, and the object died under it }
{$mode objfpc}{$H+}
uses SysUtils;
type I1 = interface ['{11111111-2222-3333-4444-555555555555}'] procedure P; end;
  I2 = interface ['{11111111-2222-3333-4444-555555555556}'] function N: Integer; end;
  T = class(TInterfacedObject, I1, I2) id: Integer; constructor Create(i: Integer); procedure P; function N: Integer; destructor Destroy; override; end;
  TN = class(TObject, IInterface, I1) function QueryInterface(constref IID: TGUID; out Obj): LongInt; cdecl; function _AddRef: LongInt; cdecl; function _Release: LongInt; cdecl; procedure P; end;
constructor T.Create(i: Integer); begin id := i; end;
procedure T.P; begin WriteLn('P ', id, ' ', RefCount); end;
function T.N: Integer; begin Result := RefCount; end;
destructor T.Destroy; begin WriteLn('gone ', id); inherited; end;
function TN.QueryInterface(constref IID: TGUID; out Obj): LongInt; cdecl; begin if GetInterface(IID, Obj) then Result := 0 else Result := E_NOINTERFACE; end;
function TN._AddRef: LongInt; cdecl; begin Write('+'); Result := -1; end;
function TN._Release: LongInt; cdecl; begin Write('-'); Result := -1; end;
procedure TN.P; begin WriteLn('TN.P'); end;
procedure Reuse;
var i: I1; j: I2; a: IUnknown; k: Integer;
begin
  a := T.Create(1);
  for k := 1 to 3 do if Supports(a, I1, i) then i.P;
  if Supports(i, I2, j) then WriteLn('n ', j.N);
  a := T.Create(2);
  if Supports(a, I1, i) then i.P;
  j := nil;
  a := nil;
  if not Supports(TObject.Create, I1, i) then WriteLn('miss ', i = nil);
  WriteLn('end reuse');
end;
procedure Query;
var a: IUnknown; i: I1; j: I2; n: TN;
begin
  a := T.Create(3);
  WriteLn(a.QueryInterface(I1, i)); i.P;
  WriteLn(i.QueryInterface(I2, j)); a := nil; i := nil;
  WriteLn(j.N);
  n := TN.Create;
  if n.GetInterface(I1, i) then i.P;
  i := nil; WriteLn;
  if n.QueryInterface(I1, i) = 0 then i.P;
  i := nil; WriteLn;
  WriteLn('end query');
end;
procedure Sole(o: T); var i: I1; begin if Supports(o, I1, i) then i.P; WriteLn('leaving'); end;
begin Reuse; Query; Sole(T.Create(4)); WriteLn('after'); end.
