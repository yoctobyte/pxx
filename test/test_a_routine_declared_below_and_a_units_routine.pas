program test_a_routine_declared_below_and_a_units_routine;
{$mode objfpc}{$H+}
uses names_scope_unit, sysutils;
type TC = class
    Arr2: array[0..1] of Integer;
    class var CV, Name: Integer; const K = 7; Tk: Integer = 8;
    class function CF: Integer; class function CG(x: Integer): Integer; static;
    class procedure P; class procedure Q; static; procedure R;
  end;
var CV: Integer = 50; Name: Integer = 51; 
const K = 70; Tk = 80;
function CF: Integer; begin CF := 500; end;
function Early: string; begin Early := IntToStr(5) + names_scope_unit.Name + UpperCase('x') + BoolToStr(true, true) + IntToStr(Ord('a')) + IntToStr(Length('abc')) + IntToStr(Abs(-4)) + Trim(' t '); end;
function IntToStr(i: Integer): string; begin IntToStr := '<mine>'; end;
function UpperCase(const s: string): string; begin UpperCase := '<up>'; end;
function Ord(c: Char): Integer; begin Ord := 1; end;
function Length(const s: string): Integer; begin Length := 99; end;
function Abs(i: Integer): Integer; begin Abs := 98; end;
function Trim(const s: string): string; begin Trim := '<trim>'; end;
function Late: string; begin Late := IntToStr(5) + UpperCase('x') + IntToStr(Ord('a')) + Trim(' t '); writeln(Ord('a'), Length('abc'), Abs(-4)); end;
class function TC.CF: Integer; begin Result := 5; end;
class function TC.CG(x: Integer): Integer; begin Result := 6 + x; end;
class procedure TC.P;
  procedure N;
    procedure NN; begin writeln('NN ', K, ' ', CV, ' ', Tk); end;
  begin CV := CV + 1; writeln('P ', K, ' ', Tk, ' ', CV, ' ', Name, ' ', CF, ' ', CG(1)); NN; end;
begin CV := 1; Name := 2; N; end;
class procedure TC.Q; procedure N; begin CV := CV + 1; writeln('Q ', K, ' ', Tk, ' ', CV, ' ', CG(2)); end; begin N; end;
procedure TC.R; procedure N; begin CV := CV + 1; writeln('R ', K, ' ', Tk, ' ', CV, ' ', CF, ' ', CG(3)); end; begin N; end;
begin
  TC.P; TC.Q; TC.Create.R; writeln(CV, ' ', Name, ' ', K, ' ', TC.CV); writeln(Early); writeln(Late);
end.
