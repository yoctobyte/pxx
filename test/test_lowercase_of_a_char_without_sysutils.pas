{$mode objfpc}{$H+}
{ without SysUtils: System's own }
var c: Char; s: string;
begin c := 'Q'; s := 'AbC'; WriteLn(LowerCase(c), Ord(LowerCase(c)), LowerCase(s), UpCase(s), UpCase(c), LowerCase('X'), LowerCase('XY')); c := LowerCase(c); WriteLn(c, LowerCase(s[1]) = 'a', LowerCase(c) in ['q']); case LowerCase(s[3]) of 'c': WriteLn('ok'); end; end.
