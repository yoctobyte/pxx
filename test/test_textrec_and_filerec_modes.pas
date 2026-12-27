{ Mode, Handle and Name of file variables }
{$mode objfpc}{$H+}
uses SysUtils;
var f: Text; b: file; t: file of Integer; i: Integer;
function M(x: Integer): string;
begin case x of fmClosed: Result := 'closed'; fmInput: Result := 'input'; fmOutput: Result := 'output'; fmInOut: Result := 'inout'; else Result := '?'; end; end;
begin
  WriteLn(M(TextRec(Output).Mode), ' ', M(TTextRec(StdErr).Mode), ' ', TextRec(Output).Handle, ' ', TTextRec(ErrOutput).Handle, TextRec(Input).Handle);
  Assign(f, 'tmp_mode.txt'); Write(M(TextRec(f).Mode)); Rewrite(f); Write(' ', M(TextRec(f).Mode)); WriteLn(f, 'hello'); Close(f); Write(' ', M(TextRec(f).Mode));
  Append(f); Write(' ', M(TextRec(f).Mode)); Close(f); Reset(f); Write(' ', M(TextRec(f).Mode)); WriteLn(' ', TextRec(f).Handle > 2, ' ', string(TextRec(f).Name)); Close(f);
  Assign(b, 'tmp_mode.txt'); Write(M(FileRec(b).Mode)); Reset(b, 1); Write(' ', M(FileRec(b).Mode), ' ', FileRec(b).RecSize); Close(b);
  FileMode := 0; Reset(b, 1); Write(' ', M(TFileRec(b).Mode)); Close(b); WriteLn(' ', M(FileRec(b).Mode));
  Assign(t, 'tmp_mode.txt'); Rewrite(t); i := 3; Write(t, i); WriteLn(M(FileRec(t).Mode), FileRec(t).RecSize); Close(t); Erase(t);
end.
