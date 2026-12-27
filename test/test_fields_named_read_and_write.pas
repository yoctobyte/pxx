{ classes and records }
{$mode objfpc}{$H+}
type TC = class read: Integer; X: Integer; end; TD = class X, write: Integer; read, y: string; end;
var c: TC; d: TD;
begin c := TC.Create; c.read := 4; c.X := c.read + 1; WriteLn(c.read, c.X); d := TD.Create; d.write := 3; d.read := 'r'; WriteLn(d.write, d.read); with d do begin X := 1; y := 'q'; end; WriteLn(d.X, d.y); end.
