{ An exception raised by a Variant operator inside a write statement reaches
  the enclosing `except`, as one raised by an ordinary function call does.
  wasm32 printed the line, skipped the handler and died at exit. Output is
  fpc 3.2.2's. bug-a-wasm32-a-raise-inside-a-variant-operator-in-a-write-escapes-its-try }
program a;
{$mode objfpc}
uses sysutils;
var v: Variant; s: string;
function Boom: Integer; begin raise Exception.Create('boom'); end;
begin
  try writeln(Boom); except on e: Exception do writeln('1 caught'); end;
  v := 'abc';
  try s := v + 1; writeln(s); except on e: Exception do writeln('2 caught'); end;
  try writeln(v + 1); except on e: Exception do writeln('3 caught'); end;
  try writeln('x', v + 1); except on e: Exception do writeln('4 caught'); end;
  writeln('end');
end.
