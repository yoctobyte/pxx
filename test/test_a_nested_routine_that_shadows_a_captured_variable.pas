program test_a_nested_routine_that_shadows_a_captured_variable;
{$mode objfpc}
{ a captured variable is passed to a nested routine by name; where the caller
  has a variable of its own by that name, the enclosing one must still go }
type
  TBox = class
    F: Integer;
    function Run(k: Integer): Integer;
  end;

function Outer(p: Integer): Integer;
var k, e: Integer; s: AnsiString; a: array of Integer; f: array[1..3] of Integer; d: Double;
  procedure Emit(x: Integer);
  begin
    k := x * 10; e := e + k; s := s + 'e';
    SetLength(a, Length(a) + 1); a[High(a)] := x; f[2] := f[2] + x; d := d + 0.5;
  end;
  function Local(x: Integer): Integer;
  var k: AnsiString;
  begin
    k := 'own';
    Emit(x + 1);
    Local := Length(k);
  end;
  function Param(e: Integer; s: Integer; a: Double): Integer;
  var f: Integer;
  begin
    f := 4;
    Emit(1);
    Param := e + s + f + Round(a);
  end;
  function Through(x: Integer): Integer;     { shadows, and so does the routine inside }
  var k: Integer;
    procedure Deep(e: Integer);
    begin
      Emit(e);
      k := k + e;
    end;
  begin
    k := 100;
    Deep(x);
    Emit(x);
    Through := k;
  end;
  procedure Rec(n: Integer);                  { calls itself from inside a shadowing routine }
    procedure Again(k: Integer);
    begin
      if k > 0 then Rec(k - 1);
    end;
  begin
    k := k + n;
    Again(n);
  end;
begin
  k := 1; e := 0; s := ''; d := 0; f[1] := 0; f[2] := 0; f[3] := 0;
  writeln('local ', Local(p), ' k ', k, ' e ', e, ' s ', s);
  writeln('param ', Param(7, 8, 9), ' k ', k, ' e ', e, ' s ', s);
  writeln('through ', Through(3), ' k ', k, ' e ', e, ' s ', s);
  Rec(4);
  writeln('rec k ', k, ' a ', Length(a), ' ', a[0], a[1], a[2], a[3], ' f ', f[2], ' d ', d:0:1);
  Outer := k + e;
end;

function Res(n: Integer): Integer;            { the enclosing Result }
  procedure Add(x: Integer);
  begin
    Result := Result + x;
  end;
  function Twice(x: Integer): AnsiString;
  begin
    Result := 'r';
    Add(x);
    Add(x);
    Result := Result + 's';
  end;
  function Count(x: Integer): Integer;
  begin
    if x > 0 then Count := Count(x - 1) + 1 else Count := 0;
    Res := Res + 100;
  end;
begin
  Result := n;
  writeln('twice ', Twice(5), ' ', Result);
  writeln('count ', Count(2), ' ', Result);
end;

function TBox.Run(k: Integer): Integer;
  procedure Bump;
  begin
    F := F + 1; k := k * 2;
  end;
  procedure Mid;
  var k: Integer;
  begin
    k := 5;
    Bump;
    F := F + k;
  end;
begin
  Mid;
  Run := k * 100 + F;
end;

var b: TBox;
begin
  writeln(Outer(5));
  writeln(Res(1));
  b := TBox.Create;
  writeln('method ', b.Run(3));
  b.Free;
end.
