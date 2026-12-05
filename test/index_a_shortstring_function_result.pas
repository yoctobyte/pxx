{ Indexing a ShortString function result directly, `g(x)[i]`, as FPC
  widestr.pas:201 does with `getascii(c, map)[1]`. Output is fpc 3.2.2's.
  bug-p-indexing-a-shortstring-function-result-does-not-parse }
program index_a_shortstring_function_result;
{$mode objfpc}
type TS8 = string[8];
var calls: longint = 0;

function g(a, b: longint): shortstring;
begin
  Inc(calls); Str(a * b, Result);
end;

function g0: shortstring;
begin
  Inc(calls); Result := 'xyz';
end;

function f8(c: char): TS8;
begin
  Result := c + c + 'q';
end;

function h(x: longint): char;
begin
  Result := g(x, 3)[1];
end;

var c: char; i, n: longint;
begin
  writeln(h(4), g(5, 5)[2], g0[3], g0()[1]);
  c := f8('k')[3];
  writeln(c, ' ', Ord(g(12, 10)[0]), ' ', f8('m')[1]);
  if g(7, 1)[1] = '7' then writeln('cmp ok');
  n := 0;
  for i := 1 to 2000 do
    if g(i, 1)[1] = '1' then Inc(n);
  writeln(n, ' ', calls);
end.
