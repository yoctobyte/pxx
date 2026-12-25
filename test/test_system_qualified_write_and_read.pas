{ System.WriteLn and friends: keywords to the lexer. }
program d1;
{$mode objfpc}{$H+}
var x: Integer = 0; s: string; t: Text; f: Integer;
begin System.WriteLn('a', 1:3); System.Write('b'); System.Writeln; System.Str(5, s); System.Val('7', x, f); System.WriteLn(s, x); system.Assign(t, '/dev/null'); System.Rewrite(t); System.WriteLn(t, 'x'); System.Close(t); if System.Length(s) = 1 then System.Inc(x); System.SetLength(s, 3); System.Dec(x, 2); WriteLn(System.Copy('abc', 2, 1), System.Pos('c', 'abc'), System.High(x), System.SizeOf(x), System.Ord('a')); System.Halt(0); end.
