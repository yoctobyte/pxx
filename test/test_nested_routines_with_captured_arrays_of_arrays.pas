program test_nested_routines_with_captured_arrays_of_arrays; {$mode objfpc}{$H+}
type IFoo = interface function N: Integer; end; TFoo = class(TInterfacedObject, IFoo) v: Integer; destructor Destroy; override; function N: Integer; end;
 R = record i: IFoo; s: string; end; A = array[1..2] of R; A1 = array[1..1] of IFoo; D = array of string; FD = array[-1..1] of D; DD = array of D; FF = array[0..1] of FD;
var live: Integer; g: A; q: string;
destructor TFoo.Destroy; begin dec(live); v := -1; inherited; end; function TFoo.N: Integer; begin N := v; end;
function mi(n: Integer): IFoo; var t: TFoo; begin inc(live); t := TFoo.Create; t.v := n; mi := t; end;
procedure fl(out x: A); begin x[1].i := mi(1); x[2].i := mi(2); x[1].s := q + 'a'; end;
function em: A; begin end;
function fu: A; begin fl(result); end;
procedure c0; begin fl(g); g := em; g := fu; write(g[1].s); finalize(g); end;
procedure c1; var l: A; begin fl(l); l := em; l := fu; l := fu; write(l[2].i.N); end;
procedure c2; begin c0; c1; write(live); end;
procedure c3; var a: FD; procedure n; begin setlength(a[-1], 2); a[-1][1] := q + 'x'; a[1] := a[-1]; a[0] := nil; end; begin n; write(a[-1][1], length(a[1])); setlength(a[1], 5); n; write(length(a[1])); end;
procedure c4; var a: DD; f: FF; procedure n; begin setlength(a, 2); setlength(a[1], 2); a[1][1] := q + 'x'; f[1] := f[0]; setlength(f[1][1], 3); f[1][1][2] := 'z'; insert('k', f[1][1], 0); end; begin n; write(a[1][1], length(f[1][1]), f[1][1][3]); end;
procedure c5; var a: FD; procedure n(k: Integer); procedure m; begin a[k] := copy(a[k - 1], 0, 1); insert('p', a[k], 0); end; begin setlength(a[k - 1], 2); a[k - 1][0] := 'u'; m; end; begin n(0); n(1); write(length(a[-1]), length(a[0]), length(a[1]), a[0][1]); end;
procedure c6; var a: A1; procedure n; begin a[1] := mi(5); end; function z: A1; begin z := a; end; begin n; write(a[1].N, live); a := z; write(a[1].N, live); end;
procedure c7; begin c6; write(live); end;
procedure c8; var a: FD; s: string; procedure n; begin for s in a[1] do write(s); write(high(a[1]), low(a), high(a)); end; begin setlength(a[1], 2); a[1][0] := #97; a[1][1] := q; n; end;
begin q := 'q'; q := q + 'r'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; c8; writeln; writeln; end.
