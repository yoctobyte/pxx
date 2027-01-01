program test_names_in_methods_nested_routines_and_with;
{$mode objfpc}{$H+}
uses names_scope_unit;
type
  TSub = class(TShape)
    Title: string;
    Inner: TPt;
    function Name: string; override;
    procedure Go;
    procedure Show(const s: string; n: Integer); overload;
  end;
  TOuter = record X: Integer; P: TPt; Count: string; end;
function TSub.Name: string; begin Result := 'TSub/' + inherited Name; end;
procedure TSub.Show(const s: string; n: Integer); begin writeln('two ', s, n); end;
procedure TSub.Go;
var X: Integer;
  procedure Nest;
  var Count: Integer;
  begin
    Count := 1; X := X + Count; Self.Count := Self.Count + 10;
    writeln('nest ', Count, ' ', X, ' ', Self.Count, ' ', Limit, ' ', Title, ' ', Name);
    with Inner do begin X := 41; Y := X + 1; end;
    writeln('inner ', Inner.X, ' ', Inner.Y, ' ', X);
  end;
begin
  X := 3; Title := 'mine'; Count := 5; Kind := 9;
  Nest; Show('a'); names_scope_unit.Show('b'); Show('c', 2);
  with Inner do writeln(X, ' ', Y, ' ', Count, ' ', names_scope_unit.X);
  writeln(X, ' ', names_scope_unit.Title, ' ', names_scope_unit.TShape.Limit, ' ', Limit);
end;
var s: TSub; o: TOuter; a: array[0..2] of TOuter; i: Integer; q: ^TOuter;
function F(var n: Integer): Integer; begin Inc(n); F := n - 1; end;
begin
  s := TSub.Create; s.Go;
  o.X := 1; o.P.X := 2; o.P.Y := 3; o.Count := 'oc';
  with o, P do begin writeln(X, ' ', Y, ' ', Count); X := 20; end;
  writeln(o.X, ' ', o.P.X);
  with o.P, o do writeln(X, ' ', Y);
  i := 0;
  with a[F(i)] do begin X := 11; P.X := 12; Count := 'z'; X := X + 1; end;
  writeln(i, ' ', a[0].X, ' ', a[0].P.X, ' ', a[0].Count);
  i := 1; with a[i] do begin i := 2; X := 77; end; writeln(a[1].X, ' ', a[2].X);
  q := @a[1]; with q^ do begin q := @a[2]; X := 78; end; writeln(a[1].X, ' ', a[2].X);
  with s do begin writeln(Name, ' ', Count, ' ', Kind, ' ', Limit, ' ', Title); Count := 55; Made := 3; end;
  writeln(s.Count, ' ', Count, ' ', TShape.Made, ' ', TSub.Made);
  with TSub.Create do begin Count := 8; Show('tmp'); Free; end;
  s.Free;
end.
