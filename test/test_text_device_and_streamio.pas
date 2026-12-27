{ a Text with functions of its own; AssignStream }
{$mode objfpc}{$H+}
uses SysUtils, Classes, StreamIO;
var f: Text; m: TStringStream; s: string; i: Integer; d: Double; c: Char; n: Integer = 0;
procedure UpInOut(var t: TextRec); begin Write('['); for i := 0 to t.BufPos - 1 do Write(UpCase(Char(t.BufPtr^[i]))); Write(']'); Inc(n, t.BufPos); t.BufPos := 0; end;
procedure UpClose(var t: TextRec); begin WriteLn('closed'); end;
procedure UpOpen(var t: TextRec); begin t.InOutFunc := @UpInOut; t.FlushFunc := nil; t.CloseFunc := @UpClose; WriteLn('open ', t.Mode = fmOutput); end;
begin
  m := TStringStream.Create(''); AssignStream(f, m); Rewrite(f); WriteLn(f, 'one ', 2, ' ', 3.5:0:2); Write(f, 'x':3, True); WriteLn(f); WriteLn(f, 42); Close(f); Write(m.DataString); WriteLn(m.Size);
  Append(f); WriteLn(f, 'more'); Close(f); WriteLn(m.Size);
  m.Position := 0; Reset(f); ReadLn(f, s); WriteLn('<', s, '>'); Read(f, c, c, c); ReadLn(f, s); WriteLn(c, s); ReadLn(f, i); WriteLn(i, Eof(f)); while not Eof(f) do begin ReadLn(f, s); WriteLn(s); end; Close(f); m.Free;
  try AssignStream(f, nil); except on E: EInOutError do WriteLn(E.Message, E.ErrorCode); end;
  Assign(f, ''); TextRec(f).OpenFunc := @UpOpen; Rewrite(f); Write(f, 'abc'); WriteLn(f, 'def', 1); Close(f); WriteLn(n);
  Assign(f, 'text_device.tmp'); Rewrite(f); WriteLn(f, 'file'); Close(f); Reset(f); ReadLn(f, s); Close(f); Erase(f); WriteLn(s, TextRec(f).Mode = fmClosed);
end.
