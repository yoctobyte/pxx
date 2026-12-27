{ against procedural types; fpc 3.2.2 has none of it }
{$mode delphi}
type TF<T> = function(constref a: T): Integer; TM<T> = function(constref a: T): Integer of object; TR<T> = reference to function(const a: T): Integer;
TC<T> = class class procedure K(const x: TM<T>); overload; class procedure K(const x: TF<T>); overload; class procedure K(const x: TR<T>); overload; end;
class procedure TC<T>.K(const x: TM<T>); begin WriteLn('m'); end; class procedure TC<T>.K(const x: TF<T>); begin WriteLn('f'); end; class procedure TC<T>.K(const x: TR<T>); begin WriteLn('r ', x.Invoke(3)); end;
function G(constref a: Integer): Integer; begin Result := a; end;
var r: TR<Integer>; f: TF<Integer>; m: TM<Integer>;
begin r := function(const a: Integer): Integer begin Result := a * 2; end; f := G; m := nil; TC<Integer>.K(r); TC<Integer>.K(f); TC<Integer>.K(m); TC<Integer>.K(G); TC<Integer>.K(@G);
TC<Integer>.K(function(const a: Integer): Integer begin Result := a * 3; end); end.
