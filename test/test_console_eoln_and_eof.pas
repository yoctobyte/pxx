{ Eoln, Eof and Read(c) on the console }
var c: Char; s: string; i, n: Integer;
begin Write('> '); ReadLn(s); Write('[', s, ']'); n := 0; while not Eoln do begin Read(c); Write(c, '.'); end; ReadLn; Read(i); Write(i); if Eoln then Write('E'); ReadLn; while not Eof do begin Read(c); if c = #10 then Inc(n) else Write(Ord(c), ' '); end; WriteLn(n); if Eof(Input) then WriteLn('end'); end.
