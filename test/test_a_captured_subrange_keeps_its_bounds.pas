{ R+: a nested routine stores into a subrange variable of its parent }
{$mode objfpc}{$R+}
uses SysUtils;
type TS = 1..10;
procedure A(k: Integer);
var v: TS;
  procedure N(z: Integer); begin v := z; end;
begin N(k); WriteLn(v); end;
begin A(3); try A(11); except WriteLn('ea'); end; end.
