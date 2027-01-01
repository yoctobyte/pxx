program test_quotients_of_integers_as_doubles; {$mode objfpc}{$H+}
var n: Integer; c: Currency; d: Double; a: array[0..1] of Double;
procedure pc(q: Currency); begin write(q:0:4, ' '); end;
procedure pd(q: Double); begin write(q:0:8, ' '); end;
procedure pk(const q: Double); begin write(q:0:8, ' '); end;
function fc: Currency; begin fc := n / 100; end; function fx: Currency; begin Exit(n / 100); end;
function fd: Double; begin Result := n / 100; end; function fe: Double; begin Exit(n / 100); end;
begin n := 595408123; c := n / 100; write(c:0:4, ' '); pc(n / 100); write(fc:0:4, ' ', fx:0:4, ' '); d := n / 100; write(d:0:8, ' '); pd(n / 100); pk(n / 100); a[1] := n / 100; write(a[1]:0:8, ' ', fd:0:8, ' ', fe:0:8); writeln; end.
