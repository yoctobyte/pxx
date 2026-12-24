{$mode objfpc}{$H+}
type T = class k: LongInt; constructor Num(a: LongInt); procedure Go; function Me: T; end;
constructor T.Num(a: LongInt); begin k := a; end; procedure T.Go; begin WriteLn('go ', k); end; function T.Me: T; begin Inc(k); Result := Self; end;
var i: LongInt;
begin T.Num(3).Go; T.Num(4).Me.Go; T.Num(5).k := 7; i := T.Num(8).Me.k; WriteLn(i); end.
