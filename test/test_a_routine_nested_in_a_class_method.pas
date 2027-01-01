program test_a_routine_nested_in_a_class_method;
{$mode objfpc}{$H+}
type
  TC = class
    class function CF: Integer; virtual; class function Who: string; class procedure P(a: Integer);
    class procedure S; static; class function ST(x: Integer): Integer; static;
  end;
  TD = class(TC) class function CF: Integer; override; end;
function Who: string; begin Who := 'global'; end;
class function TC.CF: Integer; begin Result := 5; end;
class function TD.CF: Integer; begin Result := 6; end;
class function TC.Who: string; begin Result := ClassName; end;
class function TC.ST(x: Integer): Integer; begin Result := x * 2; end;
class procedure TC.P(a: Integer);
  procedure N(b: Integer);
    procedure NN; begin writeln('NN ', CF, ' ', Who, ' ', Self.ClassName, ' ', a + b, ' ', ST(a)); end;
  begin writeln(CF, ' ', Who, ' ', Self.ClassName, ' ', Self.CF, ' ', a, b); NN; if b > 0 then N(b - 1); end;
  procedure W; begin writeln('W ', Who); end;
begin N(1); W; writeln(Who, ' ', CF); end;
class procedure TC.S;
  procedure N; begin writeln('S ', ST(4)); end;
begin N; writeln(ST(5)); end;
begin TC.P(3); TD.P(4); TC.S; end.
