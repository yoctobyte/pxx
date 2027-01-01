program test_small_records_from_every_kind_of_call_by_value; {$mode objfpc}{$H+}
var kase: Integer;
type TR = record a: Integer; b: SmallInt; end; T1 = packed record a, b, c: Byte; end; T4 = record s: Single; end; TS = record s: string; end; T5 = packed record a: Byte; c: LongWord; end;
 generic TT<T> = class type TM = function: T of object; public r: T; function v: T; virtual; function n: T; class function cv: T; virtual; property p: T read v; end;
 generic TI<T> = interface function i: T; property pi: T read i; end; generic TX<T> = class(TInterfacedObject, specialize TI<T>) r: T; function i: T; end;
 AR = specialize TT<TR>; A1 = specialize TT<T1>; A4 = specialize TT<T4>; AS_ = specialize TT<TS>; A5 = specialize TT<T5>; XR = specialize TX<TR>; X1 = specialize TX<T1>; IR = specialize TI<TR>; I1 = specialize TI<T1>; CR = class of AR; TFR = function: TR; TF1 = function: T1;
function TT.v: T; begin result := r; end; function TT.n: T; begin result := r; end; class function TT.cv: T; begin result := default(T); end; function TX.i: T; begin result := r; end;
procedure vr(x: TR); begin write(x.a, ',', x.b, ' '); x.a := 1; end; procedure v1(x: T1); begin write(x.a, x.b, x.c, ' '); end; procedure v4(x: T4); begin write(x.s:0:2, ' '); end; procedure vs(x: TS); begin write(x.s, ' '); x.s := x.s + 'q'; end; procedure v5(x: T5); begin write(x.a, x.c, ' '); end;
function fr: TR; begin result.a := 8; result.b := 9; end; function f1: T1; begin result.a := 1; result.b := 2; result.c := 3; end;
procedure two(const s: string; x: TR; y: T1; z: TR); begin write(s, x.a, x.b, y.c, z.a, z.b, ' '); end;
var o: AR; oo1: A1; o4: A4; os: AS_; o5: A5; i: IR; ii1: I1; x: XR; xx1: X1; c: CR; g: TFR; g1: TF1; m: AR.TM; m1: A1.TM; l: TR;
procedure main;
begin case kase of 0: begin vr(o.v); vr(o.n); vr(o.p); end; 1: begin v1(oo1.v); v1(oo1.p); end; 2: begin v4(o4.v); v4(o4.n); end; 3: begin vs(os.v); vs(os.p); vs(os.n); end; 4: begin v5(o5.v); v5(o5.n); end; 5: begin vr(i.i); vr(i.pi); end; 6: v1(ii1.i); 7: begin vr(c.cv); vr(AR.cv); end; 8: begin vr(g()); v1(g1()); end; 9: begin vr(m()); v1(m1()); end;
 10: two('a', o.v, oo1.v, i.i); 11: two('b', g(), ii1.i, m()); 12: begin l := o.v; vr(l); l := c.cv; vr(l); l := i.i; vr(l); l := g(); vr(l); end; end; writeln;
end;
begin o := AR.Create; o.r := fr; oo1 := A1.Create; oo1.r := f1; o4 := A4.Create; o4.r.s := 2.5; os := AS_.Create; os.r.s := 'st'; o5 := A5.Create; o5.r.a := 4; o5.r.c := 70000; x := XR.Create; x.r := fr; i := x; xx1 := X1.Create; xx1.r := f1; ii1 := xx1; c := AR; g := @fr; g1 := @f1; m := @o.v; m1 := @oo1.n;
  for kase := 0 to 12 do main;
end.
