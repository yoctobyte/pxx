{ Dict[2] := x where Dict is read-only }
{$mode objfpc}{$H+}
uses Generics.Collections;
type TMD = class(specialize TDictionary<Integer, string>) end; TMP = specialize TPair<Integer, string>;
 TT = class F: TMD; procedure Go; property Dict: TMD read F; end;
 TBase = class A: array[0..3] of Integer; function G(i: Integer): Integer; procedure S(i, v: Integer); property X[i: Integer]: Integer read G write S; default; end;
 TDer = class(TBase) end; TU = class F: TDer; procedure Go; property D: TDer read F; end;
function TBase.G(i: Integer): Integer; begin Result := A[i]; end; procedure TBase.S(i, v: Integer); begin A[i] := v; end;
procedure TU.Go; begin F := TDer.Create; D[2] := 5; Self.D[1] := 6; WriteLn(D[1] + D[2]); D.Free; end;
procedure TT.Go; begin F := TMD.Create; F.Add(2, 'a'); Dict[2] := 'b'; WriteLn(Dict[2]); Self.Dict[2] := 'c'; WriteLn(F[2]); Dict.Free; end;
var t: TT; u: TU;
begin u := TU.Create; u.Go; u.Free; t := TT.Create; t.Go; t.Free; end.
