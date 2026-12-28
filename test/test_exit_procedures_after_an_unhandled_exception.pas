{ ExitProc runs after an unhandled exception }
{$mode objfpc}{$H+}
uses SysUtils;
var f: Text; mode: string;
procedure Bye; begin WriteLn('bye ', ExitCode); end;
procedure Deep(n: Integer); var s: string; begin s := IntToStr(n); if n = 0 then raise Exception.Create('boom'); Deep(n - 1); WriteLn(s); end;
begin ExitProc := @Bye;
  Assign(f, GetTempDir + 'pxx_uf1.txt'); Rewrite(f); Write(f, 'x'); Close(f); Write('partial'); Deep(5);
end.
