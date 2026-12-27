{ outer routine, method }
{$mode objfpc}{$H+}
type generic TB<T> = class F: T; function G: T; end;
function TB.G: T; begin Result := F; end;
procedure O;
type E = (e1, e2);
  procedure I;
  type B = specialize TB<E>; var x: B; begin x := B.Create; x.F := e2; WriteLn(x.G, Ord(x.G)); x.Free; end;
var v: E;
begin v := e1; I; WriteLn(v, v < e2); end;
type TC = class procedure M; end;
procedure TC.M; type E = (e2, e1); B = specialize TB<E>; var x: B; begin x := B.Create; x.F := e1; WriteLn(x.G, Ord(x.G)); x.Free; end;
var c: TC;
begin O; c := TC.Create; c.M; c.Free; end.
