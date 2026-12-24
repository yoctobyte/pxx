{$mode objfpc}{$H+}
type T = class n: Integer; function Add: T; function Mk(k: Integer): T; procedure Asg(k: Integer); procedure Go; end;
function T.Add: T; begin Inc(n); Result := Self; end;
function T.Mk(k: Integer): T; begin n := n + k; Result := Self; end;
procedure T.Asg(k: Integer); begin WriteLn(n, ' ', k); end;
procedure T.Go; begin Mk(3).Asg(1); Add.Asg(5); Add.Mk(2).Asg(6); Add.n := 9; Mk(1).n := 4; Self.Add.Asg(7); with Self do Add.Asg(8); end;
var x: T; begin x := T.Create; x.Go; WriteLn(x.n); end.
