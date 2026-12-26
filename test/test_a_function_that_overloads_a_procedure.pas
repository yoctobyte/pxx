{ the function in an expression }
{$mode objfpc}{$H+}
procedure A(p: Pointer; x: Integer); begin WriteLn('int ', x); end;
function A(p: Pointer; const s: string; n: Integer): Integer; begin A(nil, n); A := n; end;
begin A(nil, 5); WriteLn(A(nil, 'q', 3)); end.
