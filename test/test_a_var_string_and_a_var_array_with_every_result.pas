{ The copy-out keeps records, doubles, strings and short strings. }
{$mode objfpc}{$H+}
type T255 = string[255]; T10 = string[10]; TR = record a, b, c: Int64; s: string; end;
 tc = class s: string; procedure v(var x: T10); virtual; constructor create(var x: T10); function fs(var x: T10): string; virtual; function fr(var a: array of Integer): TR; virtual; function fd(var a: array of Integer): Double; virtual; function fc(var a: array of Integer): tc; virtual; function fa(var a: array of Integer): string; virtual; function ff(var a: array of Integer): T10; virtual; function rec(var a: array of Integer; n: Integer): Integer; virtual; end;
 tf = procedure(var s: T255);
var n: Integer = 0;
procedure tc.v(var x: T10); begin x := x + 'v'; end; constructor tc.create(var x: T10); begin x := x + 'c'; s := x; end; function tc.fs(var x: T10): string; begin x := x + 's'; fs := 'r' + x; end;
function tc.fr(var a: array of Integer): TR; begin Inc(a[0]); fr.a := 1; fr.b := 2; fr.c := a[0]; fr.s := 'rs'; end; function tc.fd(var a: array of Integer): Double; begin Inc(a[0]); fd := a[0] / 2; end; function tc.fc(var a: array of Integer): tc; begin Inc(a[0]); fc := self; end; function tc.fa(var a: array of Integer): string; begin Inc(a[0]); Str(a[0], Result); Result := Result + 'z'; end; function tc.ff(var a: array of Integer): T10; begin Inc(a[0]); ff := 'ff'; end;
function tc.rec(var a: array of Integer; n: Integer): Integer; var l: array[0..1] of Integer; begin l[0] := n; l[1] := 0; if n > 0 then rec := rec(l, n - 1) + l[0] else rec := 0; Inc(a[0], 5); Inc(a[1]); end;
function nx: Integer; begin inc(n); nx := n; end; function fp(var s: T10; k: Integer): string; begin s := s + 'F'; fp := s + 'res'; end;
procedure P(var s: T255); begin s := s + 'xyz'; end; procedure R(var s: ShortString); begin s := s + 'r'; end; procedure O(out s: T255); begin s := 'out'; end; procedure K(const s: T10); begin write(s, ' '); end;
var c: tc; f: tf; b: T10; b2: T255; x: array[0..1] of Integer = (0, 0); q: TR;
begin b := 'ab'; c := tc.create(b); writeln(b, c.s); c.v(b); writeln(b); writeln(c.fs(b), b); b2 := 'q'; f := @P; f(b2); writeln(b2); O(b2); writeln(b2);
 q := c.fr(x); writeln(q.a, q.b, q.c, q.s, x[0]); writeln(c.fd(x):0:1, x[0]); writeln(c.fc(x).fc(x).s, x[0]); writeln(c.fa(x), c.fa(x), x[0]); writeln(c.ff(x), x[0]); c.fd(x); c.fa(x); writeln(x[0]); writeln(c.fr(x).s, x[0]); writeln(c.rec(x, 3), ' ', x[0], x[1]); if (c.fd(x) > 0) and (c.fd(x) > 1) then writeln(x[0]); c.free; end.
