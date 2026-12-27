{ Eoln, SeekEoln, SeekEof ask Input }
var f: Text; c: Char; n, w, x: Integer; s: string;
begin
  Assign(f, 'eoln_input.tmp'); Rewrite(f); WriteLn(f, 'abc d'); WriteLn(f, ' 1 2  3  '); WriteLn(f, 'line two'); WriteLn(f, ' 4 5'); WriteLn(f); WriteLn(f, ' 6 '); WriteLn(f); Close(f);
  Assign(Input, 'eoln_input.tmp'); Reset(Input);
  n := 0; while not Eoln do begin Read(c); Inc(n); Write(c, '.'); end; ReadLn; WriteLn(n);
  w := 0; while not SeekEoln do begin Read(x); w := w + x; end; ReadLn; WriteLn(w);
  ReadLn(s); WriteLn('<', s, '>'); n := 0; while not SeekEof do begin Read(x); n := n + x; end; WriteLn(n, Eof, Eof(Input));
  Close(Input); Erase(f);
end.
