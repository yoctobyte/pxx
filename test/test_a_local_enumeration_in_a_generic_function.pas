{ argument of a generic function }
{$mode objfpc}{$H+}
generic function Mx<T>(a, b: T): T; begin if a > b then Result := a else Result := b; end;
procedure O; type E = (e1, e2, e3); begin WriteLn(specialize Mx<E>(e2, e1)); end;
begin O; end.
