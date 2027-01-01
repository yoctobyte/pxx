program test_a_class_variable_and_a_units_routine;
{$mode objfpc}{$H+}
uses names_scope_unit;
type TC = class
    class var Name: Integer; const Show = 7;
    class function CF: Integer; class procedure P; procedure R;
  end;
function CF: Integer; begin CF := 500; end;
class function TC.CF: Integer; begin Result := 5; end;
class procedure TC.P; begin Name := 2; Name := Name + 1; writeln(Name, ' ', CF, ' ', Show); end;
procedure TC.R; begin Name := Name + 4; writeln(Name, ' ', CF, ' ', Show); end;
begin TC.P; TC.Create.R; end.
