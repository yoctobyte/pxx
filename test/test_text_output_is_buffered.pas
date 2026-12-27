{ small and large buffers, Flush, Append, a full disk }
var f, g: Text; s: string; i: Integer; b: array[0..9] of Char;
begin Assign(f, 'buffered_text.tmp'); Rewrite(f); SetTextBuf(f, b, 10); for i := 1 to 5 do Write(f, i, 'abc'); WriteLn(f, 'a longer line than the buffer'); Flush(f);
Assign(g, 'buffered_text.tmp'); Reset(g); ReadLn(g, s); WriteLn(s, Eof(g)); Close(g); WriteLn(f, 'x'); Close(f); Append(f); Write(f, 'y'); Close(f); Reset(g); while not Eof(g) do begin ReadLn(g, s); WriteLn(s); end; Close(g);
{$I-} Assign(f, '/dev/full'); Rewrite(f); WriteLn(f, 'a'); WriteLn(IOResult); Close(f); WriteLn(IOResult); Close(f); WriteLn(IOResult); Erase(g); end.
