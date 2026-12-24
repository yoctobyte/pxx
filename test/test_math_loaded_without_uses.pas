{ no `uses`: the compiler loads Math by itself (fpc needs it named) }
{$ifdef FPC}{$ifndef PXX}uses Math;{$endif}{$endif}
var d: Double;
begin
  d := 2;
  WriteLn(Sin(d):0:3, ' ', Sqrt(d):0:3, ' ', Ln(d):0:3);
end.
