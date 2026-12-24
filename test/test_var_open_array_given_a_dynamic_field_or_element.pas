{$mode objfpc}{$H+}
type TD = array of LongInt; TR = record d: TD; end; var d: TD; q: ^TD; r: TR; pr: ^TR; dd: array of TD; f: array[0..1] of TD;
procedure Sr(var x: array of LongInt); begin x[1] := x[1] + 9; WriteLn(High(x), ' ', x[0], x[1]); end;
begin SetLength(d, 2); d[0] := 5; d[1] := 6; r.d := d; pr := @r; SetLength(dd, 2); dd[1] := d; f[1] := d; q := @d; Sr(d); Sr(r.d); Sr(pr^.d); Sr(dd[1]); Sr(f[1]); Sr(q^); WriteLn(d[1]); end.
