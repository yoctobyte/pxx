{ EInOutError of files and directories }
{$mode objfpc}{$H+}
uses SysUtils;
var f: Text; b: file; w: Word; p: Integer;
procedure T(n: Integer); begin try case n of 1: begin Assign(f, '/no/x'); Reset(f); end; 2: begin Assign(f, '/etc/shadow'); Reset(f); end; 3: Close(f); 4: begin Assign(b, GetTempDir + 'pxx_ioe'); Rewrite(b, 1); Seek(b, 0); BlockRead(b, w, 2); end; 5: ReadLn(f); 6: WriteLn(f, 'x'); 7: MkDir('/etc'); 8: RmDir('/no/such'); 9: ChDir('/no/such'); 10: begin Assign(f, '/etc/passwd'); Reset(f); WriteLn(f, 'x'); end; 11: begin Close(b); Erase(b); Erase(b); end; 12: begin Assign(f, '/no/a/b'); Rewrite(f); end; 13: begin Assign(f, GetTempDir + 'pxx_ioe'); Rewrite(f); ReadLn(f, p); end; 14: begin Close(f); Erase(f); end; end; WriteLn(n, ' ok'); except on e: EInOutError do WriteLn(n, ' ', e.ErrorCode, ' ', e.Message); end; end;
begin for w := 1 to 14 do T(w); end.
