program test_a_with_and_a_unit_qualified_name;
{$mode objfpc}
uses names_scope_unit;
type TPt = record X, Y, Count: Integer; end;
  TC = class
    const Limit = 7; Lim2: Integer = 8;
    
    procedure M; class procedure S;
  end;

const Lim2 = 88;
procedure TC.M;
  procedure N; begin writeln('N ', Limit, ' ', Lim2, ' '); end;
  procedure N2; procedure N3; begin writeln('N3 ', Limit, ' ', Lim2); end; begin N3; end;
begin N; N2; writeln('M ', Limit, ' ', Lim2, ' '); end;
class procedure TC.S; procedure N; begin writeln('SN ', Limit, ' ', Lim2); end; begin N; writeln('S ', Limit); end;
var r: TPt; p: ^TPt; i: Integer; s: TShape;
begin
  r.X := 1; r.Count := 2; p := @r;
  with r do writeln(X, ' ', names_scope_unit.X, ' ', names_scope_unit.Count, ' ', Count);
  with r do begin names_scope_unit.X := 9; names_scope_unit.Count := names_scope_unit.Count + 1; Inc(names_scope_unit.X); i := names_scope_unit.X * 2; end;
  writeln(r.X, ' ', names_scope_unit.X, ' ', names_scope_unit.Count, ' ', r.Count, ' ', i);
  with p^ do writeln(names_scope_unit.X, ' ', names_scope_unit.Limit);
  s := TShape.Create; s.Count := 4;
  with s do begin writeln(names_scope_unit.Count, ' ', names_scope_unit.Name, ' ', names_scope_unit.Limit); names_scope_unit.Show('q'); names_scope_unit.Count := 1; writeln(Count); end;
  with TC.Create do M; TC.S;
end.
