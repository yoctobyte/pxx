{ strings of both kinds, IOResult }
{$mode objfpc}{$H+}
var s: string; t: ShortString;
begin GetDir(0, s); WriteLn(Length(s) > 0, s[1]); GetDir(0, t); WriteLn(s = t); {$I-} ChDir('/tmp'); WriteLn(IOResult); GetDir(0, s); WriteLn(s); ChDir('/nonexistent'); WriteLn(IOResult <> 0); end.
