{ a helper has methods Copy, Pos, Length, Ord ... }
{$mode objfpc}{$H+}
type TA = class N: Integer; end; TAH = class helper for TA function Copy(k: Integer): Integer; function Pos(k: Integer): Integer; function Length: Integer; function High(k: Integer): Integer; function Abs(k: Integer): Integer; function Concat(a, b: Integer): Integer; function Ord(k: Integer): Integer; procedure Go; end;
function TAH.Copy(k: Integer): Integer; begin Result := Self.N * k; end; function TAH.Pos(k: Integer): Integer; begin Result := k + 1; end; function TAH.Length: Integer; begin Result := 77; end; function TAH.High(k: Integer): Integer; begin Result := k + 2; end; function TAH.Abs(k: Integer): Integer; begin Result := k + 3; end; function TAH.Concat(a, b: Integer): Integer; begin Result := a * b; end; function TAH.Ord(k: Integer): Integer; begin Result := k + 4; end;
procedure TAH.Go; begin WriteLn(Copy(2), Pos(5), Length, High(1), Abs(-1), Concat(3, 4), Ord(1)); end;
var a: TA; begin a := TA.Create; a.N := 4; a.Go; with a do WriteLn(Copy(2), Pos(5), Length, High(1), Abs(-1), Concat(3, 4), Ord(1)); end.
