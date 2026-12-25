{ M(Integer) beats M(array of Integer). }
{$mode objfpc}{$H+}
type TC = class n: Integer; procedure M(const a: array of Integer); overload; procedure M(a: Integer); overload; procedure M(a: Char); overload; procedure M(const a: array of Char); overload; end;
procedure TC.M(const a: array of Integer); begin WriteLn('ai', Length(a)); end; procedure TC.M(a: Integer); begin WriteLn('i'); end; procedure TC.M(a: Char); begin WriteLn('c'); end; procedure TC.M(const a: array of Char); begin WriteLn('ac', Length(a)); end;
procedure P(const a: array of string); overload; begin WriteLn('as', Length(a)); end; procedure P(const a: string); overload; begin WriteLn('s'); end;
procedure Q(const a: array of string); overload; begin WriteLn('as', Length(a)); end; procedure Q(a: Integer); overload; begin WriteLn('i'); end;
procedure R(const a: array of Integer); var i: Integer; begin for i in a do Write(i, ' '); WriteLn(High(a)); end; procedure R2(const a: array of Integer); begin R(a); R(a[0]); end;
var c: TC; i: Integer; ch: Char; s: string; da: array of Integer; fa: array[0..1] of Integer; dd: array of array of Integer; ds: array of string;
begin c := TC.Create; i := 1; ch := 'x'; s := 'q'; c.M(i); c.M(ch); c.M([1, 2]); c.M(['a', 'b']); P(s); P([s, s]); Q(s); Q(i); SetLength(da, 3); fa[1] := 6; fa[0] := 5; R(da); R(fa); R2(da); R(fa[1]); SetLength(dd, 2, 2); dd[1][1] := 8; R(dd[1]); R(dd[1][1]); R(Copy(da, 0, 2)); SetLength(ds, 2); Q(ds); ds[1] := 'zz'; Q(ds[1]); R(c.n); end.
