program test_arrays_and_records_from_virtual_class_methods; {$mode objfpc}{$H+}
var kase: Integer;
type TR = record a: Integer; b: SmallInt; end; TQ = record q: Int64; end; TD = array of string; TF = array[1..4] of Word; TS3 = record s: string; end;
 generic TH<T> = class r: T; l: array of T; function at(j: Integer): T; virtual; function bt(j: Integer): T; class function id(const x: T): T; static; property it[j: Integer]: T read at; default; property jt[j: Integer]: T read bt; end;
 TB = class class function c(k: Integer = 3): TQ; virtual; class function e(k: Integer = 3): TR; virtual; class function d(k: Integer = 2): TD; virtual; class function s(k: Integer = 2): TS3; virtual; class function f(k: Integer = 2): TF; virtual; end; TC = class of TB;
 HR = specialize TH<TR>; HQ = specialize TH<TQ>; HF = specialize TH<TF>; HD = specialize TH<TD>; HS = specialize TH<TS3>;
function TH.at(j: Integer): T; begin result := r; end; function TH.bt(j: Integer): T; begin result := r; end; class function TH.id(const x: T): T; begin result := x; end;
class function TB.c(k: Integer): TQ; begin result.q := k * 5000000001; end; class function TB.e(k: Integer): TR; begin result.a := k; result.b := k + 1; end; class function TB.d(k: Integer): TD; var i: Integer; begin setlength(result, k); for i := 0 to k - 1 do result[i] := chr(65 + i); end; class function TB.s(k: Integer): TS3; begin result.s := chr(65 + k) + 's'; end; class function TB.f(k: Integer): TF; var i: Integer; begin for i := 1 to 4 do result[i] := i * k; end;
procedure pr(const x: TR); begin write(x.a, ',', x.b, ' '); end; procedure pq(const x: TQ); begin write(x.q, ' '); end; procedure pd(const x: TD); begin write(length(x), x[0], ' '); end; procedure ps(const x: TS3); begin write(x.s, ' '); end; procedure pf(const x: TF); begin write(x[1], x[4], ' '); end;
procedure vr(x: TR); begin write(x.a, ',', x.b, ' '); end; procedure vq(x: TQ); begin write(x.q, ' '); end;
var c: TC; r: HR; q: HQ; f: HF; d: HD; s: HS; o: TB;
procedure main;
begin case kase of 0: begin pr(r[0]); pr(r.jt[0]); pq(q[0]); pq(q.jt[1]); vr(r[0]); vq(q[0]); end; 1: begin pr(r.at(0)); pr(r.bt(0)); pq(q.at(0)); end; 2: begin pq(c.c(4)); pq(c.c); pr(c.e(4)); pr(c.e); end; 3: begin pq(TB.c(4)); pr(o.e(4)); pr(o.e); pq(o.c); end;
 4: pd(c.d); 5: pd(c.d(3)); 6: pf(HF.id(f[1])); 7: pf(f[1]); 8: pf(c.f); 9: begin ps(c.s); ps(s[0]); ps(HS.id(s[1])); end; 10: pd(d[0]); 11: pd(HD.id(d[0])); 12: begin pf(HF.id(TB.f)); pf(HF.id(c.f(4))); end; 13: pd(o.d); 14: pf(o.f); end; writeln;
end;
begin c := TB; r := HR.Create; q := HQ.Create; f := HF.Create; d := HD.Create; s := HS.Create; r.r := TB.e; q.r := TB.c; f.r := TB.f; d.r := TB.d; s.r := TB.s; o := TB.Create;
  for kase := 0 to 14 do main;
end.
