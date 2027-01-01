program test_unit_qualified_classes;
{$mode objfpc}{$H+}
uses sysutils, classes, qualified_types_a_unit, qualified_types_b_unit;
type
  IFoo = interface procedure X; end;
  generic TG<T> = class v: T; end;
  TE = class(sysutils.Exception) end;
  TP = class(classes.TPersistent, IUnknown) function QueryInterface({$ifdef fpc}constref{$else}const{$endif} iid: TGuid; out obj): LongInt; cdecl; function _AddRef: LongInt; cdecl; function _Release: LongInt; cdecl; end;
  TO2 = class(system.TObject) end;
  TI2 = class(system.TInterfacedObject, IFoo) procedure X; end;
  TD = class(qualified_types_a_unit.TObj) end;
  TC = class of qualified_types_a_unit.TObj;
  TIntf2 = interface(IFoo) procedure Y; end;
  TGI = specialize TG<qualified_types_a_unit.TObj>;
  TS = class(TD) end;
function TP.QueryInterface({$ifdef fpc}constref{$else}const{$endif} iid: TGuid; out obj): LongInt; cdecl; begin Result := 0; end;
function TP._AddRef: LongInt; cdecl; begin Result := 1; end;
function TP._Release: LongInt; cdecl; begin Result := 1; end;
procedure TI2.X; begin writeln('X'); end;
var d: TObject; i: IFoo; c: TC; g: TGI;
begin
  d := TD.Create; writeln((d as qualified_types_a_unit.TObj).N, d is qualified_types_a_unit.TObj, d is qualified_types_b_unit.TObj, d.ClassParent.ClassName, qualified_types_a_unit.TObj(d).N); d.Free;
  d := TS.Create; writeln(d is TD, d is TObj, (d as TD).K); d.Free; d := TO2.Create; writeln(d is system.TObject, d.ClassName); d.Free;
  try raise TE.Create('m'); except on e: sysutils.Exception do writeln(e.Message, e.ClassName); end;
  i := TI2.Create; i.X; c := qualified_types_a_unit.TObj; writeln(c.K, c.ClassName); g := TGI.Create; g.v := qualified_types_a_unit.TObj.Create; writeln(g.v.N); g.v.Free; g.Free;
end.
