program test_for_in_over_arrays_of_sets; {$mode objfpc}{$H+}
type TE = (ea, eb, ec, ed); TS = set of TE; TC = set of Char; A2 = array[0..1] of TS; TR = record d: array of TS; f: A2; s: TS; m: array of array of TS; end; PP = ^A2;
procedure w(const x: TS); var e: TE; begin write('['); for e in x do write(ord(e)); write(']'); end;
function f: A2; begin f[0] := [ea]; f[1] := [eb, ec]; end;
procedure c0; var a: array of TS; s: TS; begin setlength(a, 3); a[0] := [ea, ed]; a[2] := [eb]; for s in a do w(s); end;
procedure c1; var a: A2; s: TS; begin a[0] := [ea, ed]; a[1] := [eb]; for s in a do w(s); end;
procedure c2; var r: TR; s: TS; e: TE; begin setlength(r.d, 2); r.d[0] := [ec]; r.d[1] := [ea, eb]; r.f := f; r.s := [ed]; for s in r.d do w(s); for s in r.f do w(s); for e in r.s do write(ord(e)); for e in r.d[1] do write(ord(e)); end;
procedure c3; var p: PP; s: TS; begin new(p); p^ := f; for s in p^ do w(s); dispose(p); end;
procedure c4; var s: TS; begin for s in f do w(s); end;
procedure c5; var m: array of array of TS; s: TS; begin setlength(m, 2, 2); m[1][0] := [ea]; m[1][1] := [ed, ec]; for s in m[1] do w(s); end;
procedure o(const x: array of TS); var s: TS; begin for s in x do w(s); end;
procedure c6; begin o([[ea], [eb, ec]]); o(f); end;
procedure c7; var a: array of TC; x: TC; k: Char; begin setlength(a, 2); a[0] := ['a', 'x']; a[1] := ['0'..'3']; for x in a do for k in x do write(k); end;
begin c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; writeln; end.
