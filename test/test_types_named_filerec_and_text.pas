{ A program with its own FileRec and Text still has files. }
program fi1;
{$mode objfpc}{$H+}
uses SysUtils;
type FileRec = packed record Id: Integer; Name: string[10]; end; Text = record A, B: Integer; end; TTexts = array[0..1] of Text;
var f: file of FileRec; r: FileRec; t: TextFile; t2: System.Text; x: Text; xs: TTexts; s: string; raw: file; b: Byte; n: Integer;
procedure Dump(var o: TextFile; const v: Text); begin WriteLn(o, v.A, ':', v.B); end;
function Mk(a, b: Integer): Text; begin Result.A := a; Result.B := b; end;
begin
  AssignFile(f, '/tmp/fi1.dat'); Rewrite(f); r.Id := 1; r.Name := 'one'; Write(f, r); r.Id := 2; r.Name := 'two'; Write(f, r); Seek(f, 0);
  while not Eof(f) do begin Read(f, r); WriteLn(r.Id, r.Name, FilePos(f)); end; CloseFile(f);
  AssignFile(raw, '/tmp/fi1.dat'); Reset(raw, 1); BlockRead(raw, b, 1, n); WriteLn(b, n, FileSize(raw)); CloseFile(raw); DeleteFile('/tmp/fi1.dat');
  x.A := 5; x.B := 6; AssignFile(t, '/tmp/fi1.txt'); Rewrite(t); Dump(t, x); xs[1] := Mk(7, 8); Dump(t, xs[1]); Write(t, 'end'); CloseFile(t);
  Assign(t2, '/tmp/fi1.txt'); Reset(t2); while not Eof(t2) do begin ReadLn(t2, s); WriteLn(s); end; Close(t2); Erase(t2); WriteLn(FileExists('/tmp/fi1.txt'), SizeOf(Text), SizeOf(FileRec));
end.
