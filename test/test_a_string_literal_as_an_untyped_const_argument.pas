{ P('hello', 5). }
{$mode objfpc}{$H+}
procedure P(const B; n: Integer); var i: Integer; begin for i := 0 to n - 1 do Write(PChar(@B)[i]); WriteLn; end;
procedure Q(const B; n: Integer); begin WriteLn(PByte(@B)[0], ' ', n); end;
const C = 'const'; K = 65; T: string[5] = 'typed'; var s: string; a: array[0..3] of Char = 'arr!'; ch: Char;
begin P('hello', 5); P(C, 5); s := 'str'; P(s[1], 3); P(a, 4); P(T[1], 5); ch := 'z'; P(ch, 1); P(#9#9'ab', 4); end.
