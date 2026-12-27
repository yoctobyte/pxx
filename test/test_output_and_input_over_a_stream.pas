{ AssignStream(Output, m) }
{$mode objfpc}{$H+}
uses SysUtils, Classes, StreamIO;
var m: TStringStream; old: Text; s: string; i: Integer;
begin
  WriteLn('before'); m := TStringStream.Create(''); old := Output; AssignStream(Output, m); Rewrite(Output); WriteLn('captured ', 5, ' ', 1.5:0:1); Write('x'); Close(Output); Output := old; WriteLn('after ', m.Size); Write(m.DataString); WriteLn; m.Free;
  m := TStringStream.Create('12 abc'#10'next'#10); AssignStream(Input, m); Reset(Input); ReadLn(i, s); WriteLn(i, '|', s); ReadLn(s); WriteLn(s, Eof);
end.
