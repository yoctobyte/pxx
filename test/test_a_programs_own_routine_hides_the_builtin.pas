program test_a_programs_own_routine_hides_the_builtin;
{$mode objfpc}
{ a routine the program or the class declares wins over the builtin of its name;
  System.X still reaches the builtin }
type
  TNum = class
    V: Integer;
    function Round(d: Double): Integer;
    function Show: Integer;
  end;

function Int(a, b: Integer): Integer;
begin Result := a * 10 + b; end;
function Trunc(a: Integer): Integer;
begin Result := a * 10 + 2; end;
function Round(a: Integer): Integer;
begin Result := a * 10 + 3; end;
function Frac(a, b: Integer): Integer;
begin Result := a - b; end;
function SizeOf(a: Integer): Integer;
begin Result := a * 100; end;
function BitSizeOf(a, b: Integer): Integer;
begin Result := a * 1000 + b; end;
function Eof: Integer;
begin Result := 77; end;
procedure Val(a: Integer);
begin writeln('val ', a); end;

function TNum.Round(d: Double): Integer;
begin Result := V + System.Round(d); end;
function TNum.Show: Integer;
begin Result := Round(2.6); end;

var n: TNum; i: Integer;
begin
  writeln(Int(4, 2), ' ', Trunc(4), ' ', Round(4), ' ', Frac(9, 4));
  writeln(SizeOf(3), ' ', BitSizeOf(3, 1), ' ', Eof);
  Val(5);
  writeln(System.Trunc(4.7), ' ', System.Round(4.7), ' ', System.Int(4.7):0:1, ' ', System.SizeOf(Double));
  n := TNum.Create;
  n.V := 100;
  i := n.Show + Trunc(1);
  writeln(n.Show, ' ', i);
  n.Free;
end.
