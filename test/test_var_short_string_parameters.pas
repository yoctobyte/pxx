program test_var_short_string_parameters;
{$mode objfpc}{$H+}
type S7 = string[7];
procedure a1(var p: ShortString); begin p := 'abc'; end;
procedure a2(var p: S7); begin p := 'abd'; end;
procedure a3(var p: S7); begin if p <> 'q' then WriteLn('bad'); p := 'abe'; end;
procedure a4(k: LongInt; var p: ShortString); begin p := 'abf'; p := p + 'g'; end;
var s: ShortString; t: S7;
procedure go; var u: ShortString; v: S7; begin u := 'q'; v := 'q'; a1(u); WriteLn(u, u <> 'abc', u = 'abc'); a2(v); WriteLn(v, v <> 'abd'); v := 'q'; a3(v); WriteLn(v, v <> 'abe'); a4(1, u); WriteLn(u, u <> 'abfg');
 u := ''; WriteLn(u <> '', Length(u)); end;
begin a1(s); WriteLn(s, s <> 'abc'); a2(t); WriteLn(t); go; end.
