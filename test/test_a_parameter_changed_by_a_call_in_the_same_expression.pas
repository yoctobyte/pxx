{ F(n) + n }
{$mode objfpc}
function N1(n: Integer): Integer;
  function A: Integer; begin Inc(n); Result := 10; end;
begin Result := A + n; end;
function N2(n: Integer): Integer;
  function A: Integer; begin Inc(n); if n > 100 then WriteLn('x'); Result := 10; end;
begin Result := A + n; end;
function N3(n: Integer): Integer;
  function A: Integer;
    function B: Integer; begin Inc(n); Result := 10; end;
  begin Result := B; end;
begin Result := A + n; end;
function Bump(var x: Integer): Integer; begin Inc(x); Result := 10; end;
function N4(n: Integer): Integer; begin Result := Bump(n) + n; end;
function N5(n: Integer): Integer; var l: Integer; begin l := n; Result := Bump(l) + l; end;
function BumpP(x: PInteger): Integer; begin Inc(x^); Result := 10; end;
function N6(n: Integer): Integer; begin Result := BumpP(@n) + n; end;
begin WriteLn(N1(1), ' ', N2(1), ' ', N3(1), ' ', N4(1), ' ', N5(1), ' ', N6(1)); end.
