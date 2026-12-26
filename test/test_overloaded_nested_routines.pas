{ two nested routines of one name }
{$mode objfpc}{$H+}
procedure P; var k: Integer;
  procedure A(x: Integer); begin WriteLn('int ', x); end;
  procedure A(const s: string); begin WriteLn('str ', s); A(1); end;
begin k := 2; A(5); A('q'); end;
begin P; end.
