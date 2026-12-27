{ r.a and p^.a }
{$mode objfpc}
type PR = ^TR; TR = record a: Integer; end; TF = record k: Integer; m: array[0..2] of TR; end;
procedure Rr(p: PR); begin WriteLn(p[1].a); end;
var f: TF; pf: ^TF; q: PR;
begin f.m[1].a := 5; q := f.m; WriteLn(q[1].a); pf := @f; q := pf^.m; WriteLn(q[1].a); Rr(f.m); Rr(pf^.m); end.
