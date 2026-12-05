{ A user implicit conversion operator (`operator :=`) applies to a value or
  const call ARGUMENT as it does to an assignment, and ranks below every
  built-in conversion. FPC ppu.pas:299 calls constexp's
  `tostr(const i: Tconstexprint)` with a LongInt this way. Output is fpc
  3.2.2's. feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
program implicit_operator_converts_a_call_argument;
{$mode objfpc}{$H+}
uses SysUtils;
type
  TCE = record v: int64; neg: boolean; end;
  TNamed = record name: AnsiString; n: longint; end;

operator := (const s: int64): TCE;
begin
  Result.v := s; Result.neg := s < 0;
end;

operator := (const u: qword): TCE;
begin
  Result.v := int64(u); Result.neg := False;
end;

operator := (const s: AnsiString): TNamed;
begin
  Result.name := s + '!'; Result.n := Length(s);
end;

function tostr(const i: TCE): shortstring; overload;
begin
  Str(i.v, Result);
  if i.neg then Result := Result + '(neg)';
end;

{ a built-in conversion beats the user one: a LongInt picks this }
function pick(i: int64): AnsiString; overload; begin Result := 'int64'; end;
function pick(const c: TCE): AnsiString; overload; begin Result := 'TCE'; end;

function twice(c: TCE): int64; begin Result := c.v * 2; end;
function describe(const t: TNamed): AnsiString; begin Result := t.name + IntToStr(t.n); end;

function F: longint;
begin
  result := -3;
  writeln(tostr(result), ' ', tostr(sizeof(int64)));
end;

var w: word; i, total: longint; s: AnsiString;
begin
  F;
  w := 9;
  writeln(tostr(w), ' ', tostr(42), ' ', tostr(int64(-7)), ' ', tostr(qword(5)));
  writeln(pick(7), ' ', twice(21), ' ', twice(w + 1));
  s := 'ab';
  writeln(describe(s), ' ', describe('xyz'));
  total := 0;
  for i := 1 to 3000 do
    total := total + Length(describe(s + IntToStr(i)));
  writeln(total);
end.
