{ each its own variables }
{$mode objfpc}
procedure O(q: Integer);
procedure B(k: Integer); forward;
  procedure Pr(x: Integer); forward;
  procedure A; begin Pr(2); end;
  procedure Pr(x: Integer); begin WriteLn(x + q); end;
procedure B(k: Integer); begin WriteLn(k * q); end;
begin A; B(5); end;
begin O(3); end.
