{ ReadLn(i) of text gives error 106; reals are read }
{$mode objfpc}
uses SysUtils;
var i, j: Integer; r: Double; f: Text; s: string; q: Int64;
begin
  try ReadLn(i); WriteLn('?', i); except on e: EInOutError do WriteLn(e.ErrorCode, e.Message); end; ReadLn(s); WriteLn('[', s, ']');
  ReadLn(r, i); WriteLn(r:0:3, i); ReadLn(r); WriteLn(r:0:3); ReadLn(i, j); WriteLn(i, ' ', j); Read(q); WriteLn(q); Read(r); WriteLn(r:0:4); while not SeekEof do begin Read(i); Write(i, ' '); end; WriteLn; Read(i); WriteLn(i, IOResult);
  Assign(f, GetTempDir + 'pxx_ri2.txt'); Rewrite(f); WriteLn(f, '7 x9 8'); WriteLn(f, '5'); Close(f); Reset(f); {$I-} Read(f, i, j); WriteLn(IOResult, i, j); Read(f, i); WriteLn(IOResult, i); ReadLn(f); ReadLn(f, i); WriteLn(IOResult, i); {$I+} Close(f); Erase(f);
end.
