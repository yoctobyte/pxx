{$mode objfpc}{$H+}
type TSi = array of Single; TR = record s: TSi; l: array of Int64; f: array[0..1] of Single; end;
procedure F(const a: array of Double); overload; begin WriteLn('double ', Length(a)); end;
procedure F(const a: array of Single); overload; begin WriteLn('single ', Length(a)); end;
procedure F(const a: array of Integer); overload; begin WriteLn('integer ', Length(a)); end;
procedure F(const a: array of Int64); overload; begin WriteLn('int64 ', Length(a)); end;
procedure F(const a: array of Byte); overload; begin WriteLn('byte ', Length(a)); end;
procedure F(const a: array of string); overload; begin WriteLn('string ', Length(a)); end;
procedure F(const a: array of ShortString); overload; begin WriteLn('short ', Length(a)); end;
function G: TSi; begin SetLength(Result, 3); end;
var s: array of Single; t: TSi; l: array of Int64; b: array of Byte; d: array of Double; i: array of Integer; st: array of string; ss: array of ShortString; r: TR; fs: array[1..2] of Single; fl: array[1..2] of Int64; aa: array of TSi; ab: array[0..1, 0..1] of Single;
procedure P(const x: array of Single; y: array of Int64); begin F(x); F(y); end;
begin
  SetLength(s, 1); F(s); F(t); SetLength(l, 2); F(l); F(b); F(d); F(i); F(st); F(ss); SetLength(r.s, 4); F(r.s); F(r.l); F(r.f); F(fs); F(fl); F(G); SetLength(aa, 1, 5); F(aa[0]); F(ab[1]); P(s, l); F(Copy(s, 0, 1)); F(TSi.Create(1, 2));
end.
