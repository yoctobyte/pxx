{ varargs, deprecated }
{$mode objfpc} type T = procedure(i: Integer); cdecl; deprecated; T2 = procedure; deprecated 'no'; T3 = function(a: Integer): Integer; cdecl; varargs; var f: T; g: T2 platform; h: function(a: Integer): Integer; cdecl; varargs; k: Integer; begin f := nil; g := nil; h := nil; k := 4; writeln(assigned(f), assigned(g), assigned(h), k); end.
