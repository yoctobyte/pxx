program test_default_properties_that_give_arrays; {$mode objfpc}{$H+}
var kase: Integer;
type TF = array[1..4] of Word; TR = array[0..1] of string; TD = array of Word; TT = class function at(j: Integer): TF; function bt(j: Integer): TR; function dt(j: Integer): TD; property it[j: Integer]: TF read at; default; property bi[j: Integer]: TR read bt; property di[j: Integer]: TD read dt; property p: TF index 3 read at; end;
 TE = class function dt(j: Integer): TD; property di[j: Integer]: TD read dt; default; end;
function TT.at(j: Integer): TF; var i: Integer; begin for i := 1 to 4 do result[i] := i * j; end; function TT.bt(j: Integer): TR; begin result[0] := 'a'; result[1] := chr(65 + j); end; function TT.dt(j: Integer): TD; begin setlength(result, j + 1); result[j] := 7; end; function TE.dt(j: Integer): TD; begin setlength(result, j + 1); result[j] := 7; end;
procedure pf(const x: TF); begin write(x[1], x[4], ' '); end; procedure pr(x: TR); begin write(x[1]); end; procedure pd(x: TD); begin write(length(x), x[high(x)]); end; procedure pv(x: TF); begin x[1] := x[1] + 1; write(x[1]); end; procedure po(const x: array of Word); begin write(high(x), x[1]); end;
var t: TT; e: TE; f: TF; s: TR;
procedure main;
begin case kase of 0: pf(t[2]); 1: pf(t.it[2]); 2: pf(t.at(2)); 3: pf(t.p); 4: pv(t[3]); 5: pr(t.bi[3]); 6: pd(t.di[3]); 7: pd(e[3]); 8: po(t[3]); 9: po(t.p); 10: po(e[3]); 11: begin f := t[2]; write(f[2]); f := t.p; write(f[2]); end; 12: begin s := t.bi[1]; write(s[1]); end; 13: write(t[2][3], t.p[2], t.bi[2][1], e[3][3], length(t[2]), high(t.p), length(e[4])); end; writeln;
end;
begin t := TT.Create; e := TE.Create;
  for kase := 0 to 13 do main;
end.
