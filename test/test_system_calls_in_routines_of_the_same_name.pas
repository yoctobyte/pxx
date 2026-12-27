{ twenty routines that call System.X }
{$mode objfpc}{$H+}
procedure Val(const S: string; out V: Double; out Code: Integer);
var l: Int64;
begin if (S <> '') and (S[1] in ['$', '%']) then begin System.Val(S, l, Code); if Code = 0 then V := l; end else System.Val(S, V, Code); end;
procedure Str(x: Integer; var s: string); begin System.Str(x, s); s := '<' + s + '>'; end;
function Copy(const s: string; a, b: Integer): string; begin Result := System.Copy(s, a, b) + '!'; end;
function Length(const s: string): Integer; begin Result := System.Length(s) + 100; end;
procedure Delete(var s: string; a, b: Integer); begin System.Delete(s, a, b); s := s + '-'; end;
procedure Insert(const x: string; var s: string; a: Integer); begin System.Insert(x, s, a); s := s + '+'; end;
function Pos(const a, b: string): Integer; begin Result := System.Pos(a, b) + 10; end;
function UpCase(c: Char): Char; begin Result := System.UpCase(c); if Result = 'A' then Result := 'Z'; end;
function Abs(x: Integer): Integer; begin Result := System.Abs(x) * 2; end;
procedure Inc(var x: Integer); begin System.Inc(x, 5); end;
function Trunc(x: Double): Int64; begin Result := System.Trunc(x) + 1; end;
function Round(x: Double): Int64; begin Result := System.Round(x) + 1; end;
function Sqr(x: Integer): Integer; begin Result := System.Sqr(x) + 1; end;
function Odd(x: Integer): Boolean; begin Result := not System.Odd(x); end;
function Chr(x: Integer): Char; begin Result := System.Chr(x + 1); end;
function Random(x: Integer): Integer; begin Result := System.Random(1) + x; end;
procedure Move(const a; var b; n: Integer); begin System.Move(a, b, n); WriteLn('mv'); end;
procedure FillChar(var a; n: Integer; v: Byte); begin System.FillChar(a, n, v + 1); end;
function ParamCount: Integer; begin Result := System.ParamCount + 7; end;
function Sqrt(x: Double): Double; begin Result := System.Sqrt(x) + 1; end;
function Int(x: Double): Double; begin Result := System.Int(x) + 1; end;
function Hi(x: Word): Byte; begin Result := System.Hi(x) + 1; end;
function LowerCase(const s: string): string; begin Result := System.LowerCase(s) + '.'; end;
var d: Double; c, k: Integer; s: string;
begin Val('$ff', d, c); WriteLn(d:0:1, c); Val('2.5', d, c); WriteLn(d:0:1, c); Str(5, s); WriteLn(s); s := 'hello';
WriteLn(Copy(s, 2, 2), Length(s)); Delete(s, 1, 1); WriteLn(s); Insert('zz', s, 2); WriteLn(s); WriteLn(Pos('z', s), UpCase('a'), Abs(-4)); k := 1; Inc(k); WriteLn(k, ' ', Trunc(2.7), Round(2.7), Sqr(3), Odd(3), Chr(65), Random(4)); c := 9; Move(c, k, 4); WriteLn(k); FillChar(k, 4, 0); WriteLn(k, ' ', ParamCount, ' ', Sqrt(4):0:1, Int(2.5):0:1, Hi($0201), LowerCase('AB')); end.
