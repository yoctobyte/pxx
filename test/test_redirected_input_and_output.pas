{ Assign(Output, file), and reads and writes that name no file }
var old: Text; s: string; f: Text;
begin
  old := Output; Assign(Output, 'redirect_std.tmp'); Rewrite(Output); WriteLn('to file ', 7); Close(Output); Output := old; WriteLn('back');
  Assign(f, 'redirect_std.tmp'); Reset(f); ReadLn(f, s); WriteLn(s); Close(f);
  Assign(Input, 'redirect_std.tmp'); Reset(Input); ReadLn(s); WriteLn(s, Eof); Erase(f);
end.
