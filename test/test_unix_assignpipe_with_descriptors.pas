{ cint pair }
{$mode objfpc}{$H+}
uses BaseUnix, Unix;
var a, b: cint; s: string; n: Integer; t1, t2: Text;
begin WriteLn(AssignPipe(a, b)); s := 'hey'; fpWrite(b, s[1], 3); SetLength(s, 10); n := fpRead(a, s[1], 10); SetLength(s, n); WriteLn(s, n); fpClose(a); fpClose(b); end.
