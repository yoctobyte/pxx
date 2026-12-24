{$mode objfpc}{$H+}
type T = class n: LongInt; function Word(const w: AnsiString): Boolean; function Byte(a: LongInt): LongInt; procedure Go; function Char: LongInt; class function Int64(a: LongInt): LongInt; function Double(a: LongInt): LongInt; function AnsiString(a: LongInt): LongInt; function PChar(a: LongInt): LongInt; end;
function T.Word(const w: AnsiString): Boolean; begin WriteLn('Word ', w); Result := w = 'x'; end;
function T.Byte(a: LongInt): LongInt; begin Result := a + 1000; end;
function T.Char: LongInt; begin Result := 77; end;
class function T.Int64(a: LongInt): LongInt; begin Result := a * 2; end;
function T.Double(a: LongInt): LongInt; begin Result := a * 3; end;
function T.AnsiString(a: LongInt): LongInt; begin Result := a * 4; end;
function T.PChar(a: LongInt): LongInt; begin Result := a * 5; end;
procedure T.Go; begin if Word('-I') then WriteLn('yes') else WriteLn('no'); WriteLn(Byte(300), ' ', Char, ' ', Int64(4), ' ', Double(5), ' ', AnsiString(6), ' ', PChar(7), ' ', System.Byte(300)); Word('st'); n := Byte(1) + 1; WriteLn(n); end;
var x: T; begin x := T.Create; x.Go; end.
