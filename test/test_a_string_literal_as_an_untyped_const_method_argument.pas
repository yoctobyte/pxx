{ o.WriteBuffer(C, 5). }
{$mode objfpc}{$H+}
type TS = class procedure W(const B; n: Integer); virtual; procedure N(const B; n: Integer); end;
procedure TS.W(const B; n: Integer); var i: Integer; begin for i := 0 to n - 1 do Write(PChar(@B)[i]); WriteLn; end;
procedure TS.N(const B; n: Integer); begin W(B, n); end;
const C = 'const';
var o: TS;
begin o := TS.Create; o.W('hello', 5); o.N('hello', 5); o.W(C, 5); o.N(#65#66, 2); with o do W('with', 4); end.
