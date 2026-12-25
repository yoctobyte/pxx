{ d[1]^.N^. }
{$H+}
type PS = ^string; T = record N: PS; K: Integer; end; PT = ^T; PPT = ^PT;
function Cmp(const a, b: string): Integer; begin Cmp := Length(a) - Length(b); end;
var s: string; t1: T; a: array[0..1] of PT; d: PPT; p: PT; j: Integer;
begin s := 'abc'; t1.N := @s; t1.K := 4; a[1] := @t1; d := @a[0]; p := @t1; j := 2;
WriteLn(p^.N^, d[j - 1]^.N^, d[1]^.K, Length(d[1]^.N^)); WriteLn(Cmp(p^.N^, 'x')); WriteLn(Cmp(d[j - 1]^.N^, 'x')); end.
