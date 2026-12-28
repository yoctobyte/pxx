{ Assign(f, empty) is the console, for reading and writing }
var f, g: Text; s: string; i: Integer;
begin Assign(f, ''); Rewrite(f); WriteLn(f, 'to f'); Flush(f); WriteLn('plain'); Flush(Output); Write(f, 'part'); Close(f); WriteLn(' more'); Flush(Output); Assign(g, ''); Reset(g); ReadLn(g, i, s); WriteLn(i, s); ReadLn(g, s); WriteLn(s); Close(g); Flush(Output); Append(f); WriteLn(f, 'app'); Close(f);
Flush(Output); Assign(Output, ''); Rewrite(Output); Write('tail'); end.
