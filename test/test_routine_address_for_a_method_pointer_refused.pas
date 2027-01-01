program test_routine_address_for_a_method_pointer_refused;
{$mode objfpc}{$H+}{$modeswitch nestedprocvars}
type TO1 = procedure(x: Integer) of object; TN = procedure(x: Integer) is nested; TP = procedure(x: Integer);
  TC = class procedure M(x: Integer); procedure K(f: TO1); end; TR = record f: TO1; end;
procedure G(x: Integer); begin writeln(x); end; procedure TC.M(x: Integer); begin writeln('m', x); end; procedure TC.K(f: TO1); begin f(5); end;
procedure A1(f: TO1); begin f(1); end; procedure A2(f: TP); begin f(2); end;
var o: TO1; n: TN; p: TP; c: TC; r: TR;
begin c := TC.Create; c.K(@G); end.
