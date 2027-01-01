program test_an_address_assigned_to_a_record_error;
{$mode objfpc}
type TPt = record X, Y: Integer; end;
var r: TPt; d: Double; i: Integer;
begin
  i := 5;
  r := @i;
  with r do r := @i;
  d := @i;
  writeln(r.X, d);
end.
