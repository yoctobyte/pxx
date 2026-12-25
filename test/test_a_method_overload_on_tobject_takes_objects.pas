{ Beside a pointer and an integer. }
{$mode objfpc}
type R = record a: Integer; end; PR = ^R;
TO1 = class procedure F(p: PR); overload; procedure F(o: TObject); overload; procedure F(i: Integer); overload; end;
procedure TO1.F(p: PR); begin WriteLn('pr'); end; procedure TO1.F(o: TObject); begin WriteLn('o'); end; procedure TO1.F(i: Integer); begin WriteLn('i'); end;
var o: TO1; x: PR;
begin o := TO1.Create; o.F(x); o.F(o); o.F(3); end.
