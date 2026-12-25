unit uunit_nested_specs;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
interface
type
 generic TEn<T> = class FP: Integer; V: T; constructor Create(const a: T); function MoveNext: Boolean; class function Nm: string; end;
 generic TL<T> = class private type TSpec = specialize TEn<T>; public A: T; function GetE: TSpec; end;
 generic TO2<T> = class private type TSpec = specialize TEn<T>; public A: T; function GetE: TSpec; end;
 generic TV<T> = record x: T; class operator +(const a, b: TV): TV; end;
 TInner = class type XX = specialize TEn<Byte>; public F: XX; procedure Go; end;
 TInner2 = class type XX = specialize TEn<string>; public F: XX; procedure Go; end;
implementation
constructor TEn.Create(const a: T); begin V := a; end;
function TEn.MoveNext: Boolean; begin Inc(FP); Result := FP < 3; WriteLn('  ', V); end;
class function TEn.Nm: string; begin Result := 'en' + Chr(48 + SizeOf(T)); end;
function TL.GetE: TSpec; begin Result := TSpec.Create(A); end;
function TO2.GetE: TSpec; begin Result := TSpec.Create(A); end;
class operator TV.+(const a, b: TV): TV; begin Result.x := a.x + b.x; end;
procedure TInner.Go; begin F := XX.Create(200); F.MoveNext; WriteLn(XX.Nm); end;
procedure TInner2.Go; begin F := XX.Create('zz'); F.MoveNext; WriteLn(F.Nm); end;
end.
