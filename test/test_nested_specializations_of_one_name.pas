{ Two generic classes each with type TSpec = specialize TEn<T>. }
{$mode objfpc}{$H+}
type
 generic TEn<T> = class FP: Integer; function MoveNext: Boolean; end;
 generic TL<T> = class private type TSpec = specialize TEn<T>; public function GetE: TSpec; end;
 generic TM<K, D> = class FK: K; FD: D; procedure Put(const a: K); end;
 generic TOL<T> = class private type TSpec = specialize TEn<T>; public function GetE: TSpec; end;
function TEn.MoveNext: Boolean; begin Inc(FP); Result := FP < 3; end;
function TL.GetE: TSpec; begin Result := TSpec.Create; end;
procedure TM.Put(const a: K); begin FK := a; end;
function TOL.GetE: TSpec; begin Result := TSpec.Create; end;
type XL = specialize TL<Integer>; XM = specialize TM<string, Integer>; TO1 = class N: Integer; end; XO = specialize TOL<TO1>;
var l: XL; m: XM; o: XO;
begin l := XL.Create; m := XM.Create; m.Put('a'); o := XO.Create; WriteLn(l.GetE.MoveNext, o.GetE.MoveNext, m.FK); end.
