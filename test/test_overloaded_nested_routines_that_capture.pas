{ overloads with captures, results and calls from a sibling }
{$mode objfpc}{$H+}
procedure P; var k: Integer;
  procedure A(x: Integer); begin WriteLn('int ', x, k); end;
  function A(const s: string; n: Integer): Integer; begin A(n); A := n + k; if n > 0 then k := k + A(s, 0); end;
  procedure B; begin A(8); A('b', 1); end;
begin k := 2; A(5); WriteLn(A('q', 3)); B; end;
begin P; end.
