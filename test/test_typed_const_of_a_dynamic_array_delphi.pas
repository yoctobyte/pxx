program test_typed_const_of_a_dynamic_array_delphi;
{$mode delphi}
const
  cd: TArray<Integer> = [1, 2];
  ce: TArray<string> = nil;
procedure P;
const k: Integer = 3;
begin Inc(k); write(k, ' '); end;
begin
  P; P;
  writeln(Length(cd), ' ', cd[1], ' ', Length(ce));
end.
