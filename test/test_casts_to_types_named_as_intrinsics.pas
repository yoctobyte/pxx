{ Pos, Copy, Round, Length and others }
{$mode objfpc}{$H+}
type Pos = Word; Copy = Byte; Abs = SmallInt; Trunc = Byte; Frac = Word; UpCase = Word; Round = ShortInt; Int = LongWord; Odd = Byte; Sqr = Int64; Concat = Word; Length = Word; Chr = Word;
var i: Integer; p: Pos;
begin i := 70000; p := Pos(i); WriteLn(p, ' ', Copy(i), ' ', Abs(i), ' ', Trunc(i), ' ', Frac(i), ' ', UpCase(i), ' ', Round(i), ' ', Int(-i), ' ', Odd(i), ' ', Sqr(i) * i, ' ', Concat(i)); WriteLn(Length(i), ' ', Chr(i)); end.
